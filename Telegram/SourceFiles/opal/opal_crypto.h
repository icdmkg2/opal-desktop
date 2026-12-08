/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Opal::Crypto {

inline constexpr auto kKeySize = 32;
inline constexpr auto kNonceSize = 12;
inline constexpr auto kTagSize = 16;
inline constexpr auto kSaltSize = 16;
inline constexpr auto kPasswordIterations = 600'000;

[[nodiscard]] QByteArray RandomBytes(int size);

// PBKDF2-HMAC-SHA512, first 32 bytes: the same key WebCrypto derives with
// deriveBits({ name: "PBKDF2", hash: "SHA-512", salt, iterations }, 256).
[[nodiscard]] QByteArray DeriveKey(
	const QString &password,
	const QByteArray &salt,
	int iterations = kPasswordIterations);

// AES-256-GCM, no additional data. The result is ciphertext || 16-byte tag,
// which is what WebCrypto's AES-GCM encrypt/decrypt use too.
[[nodiscard]] QByteArray Seal(
	const QByteArray &key,
	const QByteArray &nonce,
	const QByteArray &plaintext);
[[nodiscard]] std::optional<QByteArray> Open(
	const QByteArray &key,
	const QByteArray &nonce,
	const QByteArray &sealed);

// A self-describing password envelope (JSON):
// {"v":1,"kdf":"pbkdf2-sha512","iter":N,"salt":b64,"nonce":b64,"ct":b64}
[[nodiscard]] QByteArray SealWithPassword(
	const QString &password,
	const QByteArray &plaintext);
[[nodiscard]] std::optional<QByteArray> OpenWithPassword(
	const QString &password,
	const QByteArray &envelope);
[[nodiscard]] bool IsPasswordEnvelope(const QByteArray &data);

// The same envelope shape, but with a raw 32-byte key ("kdf":"raw").
[[nodiscard]] QByteArray SealWithKey(
	const QByteArray &key,
	const QByteArray &plaintext);
[[nodiscard]] std::optional<QByteArray> OpenWithKey(
	const QByteArray &key,
	const QByteArray &envelope);

// Round-trips a known value; false means the crypto backend is broken.
[[nodiscard]] bool SelfTest();

} // namespace Opal::Crypto
