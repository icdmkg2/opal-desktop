/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_media_download.h"
#include "opal/opal_lang.h"

#include "apiwrap.h"
#include "core/application.h"
#include "core/file_utilities.h"
#include "data/data_document.h"
#include "data/data_download_manager.h"
#include "data/data_file_origin.h"
#include "data/data_media_types.h"
#include "data/data_messages.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_photo_media.h"
#include "data/data_search_controller.h"
#include "data/data_session.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "storage/storage_shared_media.h"
#include "mainwindow.h"
#include "window/window_session_controller.h"

namespace Opal {
namespace {

using Type = Storage::SharedMediaType;

constexpr auto kTypes = std::array{
	Type::PhotoVideo,
	Type::File,
	Type::MusicFile,
	Type::RoundVoiceFile,
	Type::GIF,
};

struct PendingPhoto {
	std::shared_ptr<Data::PhotoMedia> media;
	QString path;
};

struct State {
	not_null<Main::Session*> session;
	not_null<PeerData*> peer;
	base::weak_ptr<Window::SessionController> controller;
	QDir folder;
	int typeIndex = 0;
	MsgId offset = 0;
	base::flat_set<FullMsgId> seen;
	base::flat_set<QString> names;
	std::vector<PendingPhoto> photos;
	int files = 0;
	int photosSaved = 0;
	bool listed = false;
	rpl::lifetime lifetime;
};

void Toast(const std::shared_ptr<State> &state, const QString &text) {
	if (const auto strong = state->controller.get()) {
		strong->showToast(text);
	}
}

[[nodiscard]] QString UniquePath(
		const std::shared_ptr<State> &state,
		QString name) {
	name.replace(QRegularExpression(u"[\\\\/:*?\"<>|]"_q), u"_"_q);
	if (name.isEmpty()) {
		name = u"file"_q;
	}
	const auto info = QFileInfo(name);
	const auto base = info.completeBaseName();
	const auto suffix = info.suffix().isEmpty()
		? QString()
		: ('.' + info.suffix());
	auto candidate = name;
	for (auto i = 1;; ++i) {
		const auto path = state->folder.filePath(candidate);
		if (!state->names.contains(path) && !QFile::exists(path)) {
			state->names.emplace(path);
			return path;
		}
		candidate = base + u" (%1)"_q.arg(i) + suffix;
	}
}

[[nodiscard]] QString DocumentName(not_null<DocumentData*> document) {
	auto name = document->filename();
	if (!name.isEmpty()) {
		return name;
	}
	const auto ext = [&] {
		const auto mime = document->mimeString();
		if (mime.startsWith(u"video/"_q)) {
			return u".mp4"_q;
		} else if (mime == u"audio/ogg"_q) {
			return u".ogg"_q;
		} else if (mime.startsWith(u"audio/"_q)) {
			return u".mp3"_q;
		} else if (mime.startsWith(u"image/"_q)) {
			return '.' + mime.mid(6);
		}
		return QString();
	}();
	const auto prefix = document->isVoiceMessage()
		? u"voice"_q
		: document->isVideoMessage()
		? u"round"_q
		: document->isAnimation()
		? u"gif"_q
		: document->isVideoFile()
		? u"video"_q
		: u"file"_q;
	return prefix + '_' + QString::number(document->id) + ext;
}

void FlushPhotos(const std::shared_ptr<State> &state) {
	auto &photos = state->photos;
	for (auto i = begin(photos); i != end(photos);) {
		if (i->media->loaded()) {
			if (i->media->saveToFile(i->path)) {
				++state->photosSaved;
			}
			i = photos.erase(i);
		} else {
			++i;
		}
	}
	if (state->listed && photos.empty()) {
		Toast(state, Opal::Tr(u"All media saved to %1."_q).arg(
			QDir::toNativeSeparators(state->folder.absolutePath())));
		crl::on_main([=] { state->lifetime.destroy(); });
	}
}

void Add(const std::shared_ptr<State> &state, not_null<HistoryItem*> item) {
	if (!state->seen.emplace(item->fullId()).second
		|| item->forbidsSaving()) {
		return;
	}
	const auto media = item->media();
	if (!media) {
		return;
	}
	const auto origin = Data::FileOrigin(item->fullId());
	if (const auto document = media->document()) {
		if (document->isNull() || document->sticker()) {
			return;
		}
		const auto path = UniquePath(state, DocumentName(document));
		document->save(origin, path);
		if (document->loading()) {
			Core::App().downloadManager().addLoading({
				.item = item,
				.document = document,
			});
		}
		++state->files;
	} else if (const auto photo = media->photo()) {
		auto view = photo->createMediaView();
		view->wanted(Data::PhotoSize::Large, origin);
		state->photos.push_back({
			.media = std::move(view),
			.path = UniquePath(
				state,
				u"photo_%1.jpg"_q.arg(photo->id)),
		});
	}
}

void RequestNext(const std::shared_ptr<State> &state) {
	if (state->typeIndex >= int(kTypes.size())) {
		state->listed = true;
		Toast(state, Opal::Tr(u"Downloading %1 files and %2 photos…"_q)
			.arg(state->files)
			.arg(state->photos.size() + state->photosSaved));
		FlushPhotos(state);
		return;
	}
	const auto type = kTypes[state->typeIndex];
	auto request = Api::PrepareSearchRequest(
		state->peer,
		MsgId(),
		PeerId(),
		type,
		QString(),
		state->offset,
		Data::LoadDirection::Before);
	if (!request) {
		++state->typeIndex;
		state->offset = 0;
		RequestNext(state);
		return;
	}
	state->session->api().request(
		std::move(*request)
	).done([=](const Api::SearchRequestResult &result) {
		const auto parsed = Api::ParseSearchResult(
			state->peer,
			type,
			state->offset,
			Data::LoadDirection::Before,
			result);
		auto minId = MsgId();
		for (const auto id : parsed.messageIds) {
			if (const auto item = state->session->data().message(
					state->peer->id,
					id)) {
				Add(state, item);
			}
			if (!minId || id < minId) {
				minId = id;
			}
		}
		if (!minId || (state->offset && minId >= state->offset)) {
			++state->typeIndex;
			state->offset = 0;
		} else {
			state->offset = minId;
		}
		RequestNext(state);
	}).fail([=] {
		++state->typeIndex;
		state->offset = 0;
		RequestNext(state);
	}).send();
}

} // namespace

void DownloadAllMedia(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto session = &controller->session();
	const auto weak = base::make_weak(controller);
	FileDialog::GetFolder(
		controller->widget().get(),
		Opal::Tr(u"Download all media to…"_q),
		QString(),
		[=](QString &&folder) {
			const auto strong = weak.get();
			if (folder.isEmpty() || !strong) {
				return;
			}
			const auto state = std::make_shared<State>(State{
				.session = session,
				.peer = peer,
				.controller = weak,
				.folder = QDir(folder),
			});
			session->downloaderTaskFinished(
			) | rpl::on_next([=] {
				FlushPhotos(state);
			}, state->lifetime);
			session->lifetime().add([=] {
				state->lifetime.destroy();
			});
			strong->showToast(Opal::Tr(u"Collecting the chat's media…"_q));
			RequestNext(state);
		});
}

} // namespace Opal
