/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "lang/translate_provider.h"

#include "base/options.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_msg_id.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/history_item.h"
#include "lang/translate_mtproto_provider.h"
#include "lang/translate_url_provider.h"
#include "platform/platform_translate_provider.h"
#include "main/main_session.h"
#include "opal/opal_settings.h"
#include "base/weak_ptr.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QUrl>
#include <QtCore/QUrlQuery>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

namespace {

base::options::option<QString> OptionTranslateUrlTemplate({
	.id = "translate-url-template",
	.name = "Translate URL template",
	.description = "Template URL for custom translation provider."
		" Supports %q text, %f source language and %t target language.",
});

// Opal: Telegram translates only for Premium (or channels with auto
// translation). With Option::FreeTranslation, anything the server refuses
// is translated through Google's free endpoint instead, any language pair.
[[nodiscard]] QString GoogleLanguageCode(const LanguageId &id) {
	const auto code = Ui::TranslateLanguageCode(id);
	if (code == u"zh"_q) {
		const auto script = id.locale().script();
		return (script == QLocale::TraditionalHanScript)
			? u"zh-TW"_q
			: u"zh-CN"_q;
	}
	return code;
}

[[nodiscard]] std::optional<QString> ParseGoogleResponse(
		const QByteArray &body) {
	const auto parsed = QJsonDocument::fromJson(body);
	if (!parsed.isArray()) {
		return std::nullopt;
	}
	const auto root = parsed.array();
	if (root.isEmpty() || !root[0].isArray()) {
		return std::nullopt;
	}
	auto result = QString();
	for (const auto &segment : root[0].toArray()) {
		const auto parts = segment.toArray();
		if (!parts.isEmpty() && parts[0].isString()) {
			result += parts[0].toString();
		}
	}
	if (result.trimmed().isEmpty()) {
		return std::nullopt;
	}
	return result;
}

class FallbackTranslateProvider final
	: public Ui::TranslateProvider
	, public base::has_weak_ptr {
public:
	FallbackTranslateProvider(
		not_null<Main::Session*> session,
		std::unique_ptr<Ui::TranslateProvider> main,
		Fn<bool(LanguageId)> allowFallback)
	: _session(session)
	, _main(std::move(main))
	, _allowFallback(std::move(allowFallback)) {
	}

	[[nodiscard]] bool supportsMessageId() const override {
		return true;
	}

	void request(
			Ui::TranslateProviderRequest request,
			LanguageId to,
			Fn<void(Ui::TranslateProviderResult)> done) override {
		requestBatch(
			{ std::move(request) },
			to,
			[done = std::move(done)](
					int,
					Ui::TranslateProviderResult result) {
				done(std::move(result));
			},
			[] {});
	}

	void requestBatch(
			std::vector<Ui::TranslateProviderRequest> requests,
			const LanguageId &to,
			Fn<void(int, Ui::TranslateProviderResult)> doneOne,
			Fn<void()> doneAll) override {
		struct State {
			std::vector<Ui::TranslateProviderRequest> requests;
			std::vector<int> failed;
			int remaining = 0;
		};
		const auto state = std::make_shared<State>();
		state->requests = requests;
		_main->requestBatch(
			std::move(requests),
			to,
			[=](int index, Ui::TranslateProviderResult result) {
				if (!result.text && Opal::Enabled(Opal::Option::FreeTranslation)) {
					state->failed.push_back(index);
				} else {
					doneOne(index, std::move(result));
				}
			},
			crl::guard(this, [=] {
				state->remaining = int(state->failed.size());
				if (!state->remaining) {
					doneAll();
					return;
				}
				for (const auto index : state->failed) {
					const auto finish = [=](Ui::TranslateProviderResult result) {
						doneOne(index, std::move(result));
						if (!--state->remaining) {
							doneAll();
						}
					};
					if (!Opal::Enabled(Opal::Option::FreeTranslation)
						|| (_allowFallback && !_allowFallback(to))) {
						finish({ .error = Ui::TranslateProviderError::Unknown });
					} else {
						requestGoogle(resolveText(state->requests[index]), to, finish);
					}
				}
			}));
	}

private:
	[[nodiscard]] QString resolveText(
			const Ui::TranslateProviderRequest &request) const {
		if (!request.text.text.isEmpty()) {
			return request.text.text;
		}
		if (!request.msgId) {
			return QString();
		}
		const auto peer = _session->data().peerLoaded(
			PeerId(request.peerId));
		if (!peer) {
			return QString();
		}
		const auto item = _session->data().message(
			peer,
			MsgId(request.msgId));
		return item ? item->originalText().text : QString();
	}

	void requestGoogle(
			const QString &text,
			const LanguageId &to,
			Fn<void(Ui::TranslateProviderResult)> done) {
		if (text.trimmed().isEmpty()) {
			done({ .error = Ui::TranslateProviderError::Unknown });
			return;
		}
		auto url = QUrl(
			u"https://translate.googleapis.com/translate_a/single"_q);
		auto query = QUrlQuery();
		query.addQueryItem(u"client"_q, u"gtx"_q);
		query.addQueryItem(u"sl"_q, u"auto"_q);
		query.addQueryItem(u"tl"_q, GoogleLanguageCode(to));
		query.addQueryItem(u"dt"_q, u"t"_q);
		url.setQuery(query);

		const auto body = "q=" + QUrl::toPercentEncoding(text);
		auto request = QNetworkRequest(url);
		request.setHeader(
			QNetworkRequest::ContentTypeHeader,
			u"application/x-www-form-urlencoded;charset=UTF-8"_q);
		const auto reply = _network.post(request, body);
		QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
			reply->deleteLater();
			auto result = Ui::TranslateProviderResult();
			const auto parsed = (reply->error() == QNetworkReply::NoError)
				? ParseGoogleResponse(reply->readAll())
				: std::nullopt;
			if (parsed) {
				result.text = TextWithEntities{ *parsed };
			} else {
				result.error = Ui::TranslateProviderError::Unknown;
			}
			done(std::move(result));
		});
	}

	const not_null<Main::Session*> _session;
	const std::unique_ptr<Ui::TranslateProvider> _main;
	const Fn<bool(LanguageId)> _allowFallback;
	QNetworkAccessManager _network;

};

} // namespace

namespace Ui {

std::unique_ptr<TranslateProvider> CreateTranslateProvider(
		not_null<Main::Session*> session,
		Fn<bool(LanguageId)> allowFallback) {
	const auto urlTemplate = OptionTranslateUrlTemplate.value();
	if (!urlTemplate.isEmpty()
		&& urlTemplate.contains(u"%q"_q)) {
		return CreateUrlTranslateProvider(urlTemplate);
	}
	if (Core::App().settings().usePlatformTranslation()
		&& Platform::IsTranslateProviderAvailable()) {
		return Platform::CreateTranslateProvider();
	}
	return std::make_unique<FallbackTranslateProvider>(
		session,
		CreateMTProtoTranslateProvider(session),
		std::move(allowFallback));
}

QString TranslateLanguageCode(const LanguageId &id) {
	const auto code = QLocale::languageToCode(
		id.language(),
		QLocale::ISO639Part1);
	return code.isEmpty() ? id.twoLetterCode() : code;
}

TranslateProviderRequest PrepareTranslateProviderRequest(
		not_null<TranslateProvider*> provider,
		not_null<PeerData*> peer,
		MsgId msgId,
		TextWithEntities text) {
	auto result = TranslateProviderRequest{
		.peerId = uint64(peer->id.value),
		.msgId = IsServerMsgId(msgId) ? msgId.bare : 0,
		.text = std::move(text),
	};
	if (provider->supportsMessageId()) {
		return result;
	}
	if (result.msgId) {
		if (const auto i = peer->owner().message(peer, MsgId(result.msgId))) {
			result.text = i->originalText();
		}
		result.msgId = 0;
	}
	return result;
}

} // namespace Ui
