/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_crypto.h"

#include "base/openssl_help.h"
#include "base/random.h"

#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>

#include <openssl/evp.h>

namespace Opal::Crypto {
namespace {

[[nodiscard]] const unsigned char *Unsigned(const QByteArray &data) {
	return reinterpret_cast<const unsigned char*>(data.constData());
}

[[nodiscard]] QByteArray Base64(const QByteArray &data) {
	return data.toBase64();
}

[[nodiscard]] QByteArray FromBase64(const QJsonValue &value) {
	return QByteArray::fromBase64(value.toString().toLatin1());
}

[[nodiscard]] QByteArray Envelope(
		const QString &kdf,
		int iterations,
		const QByteArray &salt,
		const QByteArray &nonce,
		const QByteArray &sealed) {
	auto object = QJsonObject();
	object.insert(u"v"_q, 1);
	object.insert(u"kdf"_q, kdf);
	if (iterations > 0) {
		object.insert(u"iter"_q, iterations);
	}
	if (!salt.isEmpty()) {
		object.insert(u"salt"_q, QString::fromLatin1(Base64(salt)));
	}
	object.insert(u"nonce"_q, QString::fromLatin1(Base64(nonce)));
	object.insert(u"ct"_q, QString::fromLatin1(Base64(sealed)));
	return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

[[nodiscard]] std::optional<QJsonObject> ParseEnvelope(
		const QByteArray &data) {
	auto error = QJsonParseError();
	const auto document = QJsonDocument::fromJson(data, &error);
	if (error.error != QJsonParseError::NoError || !document.isObject()) {
		return std::nullopt;
	}
	const auto object = document.object();
	if (object.value(u"v"_q).toInt() != 1
		|| !object.value(u"nonce"_q).isString()
		|| !object.value(u"ct"_q).isString()) {
		return std::nullopt;
	}
	return object;
}

} // namespace

QByteArray RandomBytes(int size) {
	auto result = QByteArray(size, Qt::Uninitialized);
	base::RandomFill(result.data(), result.size());
	return result;
}

QByteArray DeriveKey(
		const QString &password,
		const QByteArray &salt,
		int iterations) {
	const auto utf8 = password.toUtf8();
	const auto full = openssl::Pbkdf2Sha512(
		bytes::make_span(utf8),
		bytes::make_span(salt),
		iterations);
	return QByteArray(
		reinterpret_cast<const char*>(full.data()),
		kKeySize);
}

QByteArray Seal(
		const QByteArray &key,
		const QByteArray &nonce,
		const QByteArray &plaintext) {
	if (key.size() != kKeySize || nonce.size() != kNonceSize) {
		return {};
	}
	const auto context = EVP_CIPHER_CTX_new();
	if (!context) {
		return {};
	}
	const auto guard = gsl::finally([&] { EVP_CIPHER_CTX_free(context); });
	auto result = QByteArray(plaintext.size() + kTagSize, Qt::Uninitialized);
	const auto out = reinterpret_cast<unsigned char*>(result.data());
	auto length = 0;
	auto full = 0;
	auto ok = (EVP_EncryptInit_ex(
		context,
		EVP_aes_256_gcm(),
		nullptr,
		nullptr,
		nullptr) == 1)
		&& (EVP_CIPHER_CTX_ctrl(
			context,
			EVP_CTRL_GCM_SET_IVLEN,
			kNonceSize,
			nullptr) == 1)
		&& (EVP_EncryptInit_ex(
			context,
			nullptr,
			nullptr,
			Unsigned(key),
			Unsigned(nonce)) == 1);
	if (ok && !plaintext.isEmpty()) {
		ok = (EVP_EncryptUpdate(
			context,
			out,
			&length,
			Unsigned(plaintext),
			plaintext.size()) == 1);
		full = length;
	}
	ok = ok
		&& (EVP_EncryptFinal_ex(context, out + full, &length) == 1)
		&& (EVP_CIPHER_CTX_ctrl(
			context,
			EVP_CTRL_GCM_GET_TAG,
			kTagSize,
			out + plaintext.size()) == 1);
	return ok ? result : QByteArray();
}

std::optional<QByteArray> Open(
		const QByteArray &key,
		const QByteArray &nonce,
		const QByteArray &sealed) {
	if (key.size() != kKeySize
		|| nonce.size() != kNonceSize
		|| sealed.size() < kTagSize) {
		return std::nullopt;
	}
	const auto size = sealed.size() - kTagSize;
	const auto context = EVP_CIPHER_CTX_new();
	if (!context) {
		return std::nullopt;
	}
	const auto guard = gsl::finally([&] { EVP_CIPHER_CTX_free(context); });
	auto tag = sealed.mid(size);
	auto result = QByteArray(size, Qt::Uninitialized);
	const auto out = reinterpret_cast<unsigned char*>(result.data());
	auto length = 0;
	auto full = 0;
	auto ok = (EVP_DecryptInit_ex(
		context,
		EVP_aes_256_gcm(),
		nullptr,
		nullptr,
		nullptr) == 1)
		&& (EVP_CIPHER_CTX_ctrl(
			context,
			EVP_CTRL_GCM_SET_IVLEN,
			kNonceSize,
			nullptr) == 1)
		&& (EVP_DecryptInit_ex(
			context,
			nullptr,
			nullptr,
			Unsigned(key),
			Unsigned(nonce)) == 1);
	if (ok && size > 0) {
		ok = (EVP_DecryptUpdate(
			context,
			out,
			&length,
			Unsigned(sealed),
			size) == 1);
		full = length;
	}
	ok = ok
		&& (EVP_CIPHER_CTX_ctrl(
			context,
			EVP_CTRL_GCM_SET_TAG,
			kTagSize,
			tag.data()) == 1)
		&& (EVP_DecryptFinal_ex(context, out + full, &length) == 1);
	if (!ok) {
		return std::nullopt;
	}
	return result;
}

QByteArray SealWithPassword(
		const QString &password,
		const QByteArray &plaintext) {
	const auto salt = RandomBytes(kSaltSize);
	const auto nonce = RandomBytes(kNonceSize);
	const auto key = DeriveKey(password, salt, kPasswordIterations);
	const auto sealed = Seal(key, nonce, plaintext);
	if (sealed.isEmpty()) {
		return {};
	}
	return Envelope(
		u"pbkdf2-sha512"_q,
		kPasswordIterations,
		salt,
		nonce,
		sealed);
}

std::optional<QByteArray> OpenWithPassword(
		const QString &password,
		const QByteArray &envelope) {
	const auto object = ParseEnvelope(envelope);
	if (!object
		|| object->value(u"kdf"_q).toString() != u"pbkdf2-sha512"_q) {
		return std::nullopt;
	}
	const auto iterations = object->value(u"iter"_q).toInt();
	// Keep the work bounded, whatever a crafted file says.
	if (iterations < 10'000 || iterations > 10'000'000) {
		return std::nullopt;
	}
	const auto salt = FromBase64(object->value(u"salt"_q));
	if (salt.size() < 8) {
		return std::nullopt;
	}
	return Open(
		DeriveKey(password, salt, iterations),
		FromBase64(object->value(u"nonce"_q)),
		FromBase64(object->value(u"ct"_q)));
}

bool IsPasswordEnvelope(const QByteArray &data) {
	const auto object = ParseEnvelope(data);
	return object
		&& (object->value(u"kdf"_q).toString() == u"pbkdf2-sha512"_q);
}

QByteArray SealWithKey(const QByteArray &key, const QByteArray &plaintext) {
	const auto nonce = RandomBytes(kNonceSize);
	const auto sealed = Seal(key, nonce, plaintext);
	if (sealed.isEmpty()) {
		return {};
	}
	return Envelope(u"raw"_q, 0, {}, nonce, sealed);
}

std::optional<QByteArray> OpenWithKey(
		const QByteArray &key,
		const QByteArray &envelope) {
	const auto object = ParseEnvelope(envelope);
	if (!object || object->value(u"kdf"_q).toString() != u"raw"_q) {
		return std::nullopt;
	}
	return Open(
		key,
		FromBase64(object->value(u"nonce"_q)),
		FromBase64(object->value(u"ct"_q)));
}

bool SelfTest() {
	const auto key = RandomBytes(kKeySize);
	const auto text = QByteArray("opal crypto self test");
	const auto opened = OpenWithKey(key, SealWithKey(key, text));
	if (!opened || *opened != text) {
		return false;
	}
	auto tampered = SealWithKey(key, text);
	const auto broken = OpenWithKey(RandomBytes(kKeySize), tampered);
	if (broken) {
		return false;
	}
	// RFC 6070-style sanity check of the KDF wiring: deterministic output.
	const auto a = DeriveKey(u"password"_q, QByteArray("saltsalt"), 1000);
	const auto b = DeriveKey(u"password"_q, QByteArray("saltsalt"), 1000);
	return (a.size() == kKeySize) && (a == b);
}

} // namespace Opal::Crypto
