/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_deep_stats.h"
#include "opal/opal_lang.h"

#include "apiwrap.h"
#include "core/file_utilities.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/text/format_values.h"
#include "ui/ui_utility.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"

#include <QtCore/QDateTime>
#include <QtCore/QRegularExpression>

namespace Opal {
namespace {

constexpr auto kPage = 100;
constexpr auto kCap = 20000;
constexpr auto kTopSenders = 8;
constexpr auto kTopWords = 12;
constexpr auto kMaxReplyGap = TimeId(12 * 60 * 60);

struct Message {
	TimeId date = 0;
	PeerId from = 0;
};

struct State {
	std::vector<Message> messages;
	base::flat_map<QString, int> words;
	MsgId offset = 0;
	int total = 0;
	bool stopped = false;
	bool finished = false;
	QString note;
};

[[nodiscard]] const base::flat_set<QString> &StopWords() {
	static const auto result = [] {
		auto list = base::flat_set<QString>();
		for (const auto word : {
			"the", "and", "for", "you", "that", "this", "with", "are",
			"was", "but", "not", "have", "what", "all", "can", "your",
			"just", "its", "it's", "i'm", "don't", "from", "they", "there",
			"will", "one", "about", "out", "get", "like", "how", "when",
			"yes", "now", "has", "had", "him", "her", "his", "she", "our",
			"who", "why", "too", "then", "them", "also", "some", "any",
			"https", "http", "www", "com",
			"\xD7\xA9\xD7\x9C",
		}) {
			list.emplace(QString::fromUtf8(word));
		}
		// Common Hebrew words of three letters and more.
		for (const auto word : {
			u"זהו"_q, // zehu
			u"אבל"_q, // aval
			u"הוא"_q, // hu
			u"היא"_q, // hi
			u"אני"_q, // ani
			u"אתה"_q, // ata
			u"אתם"_q, // atem
			u"אנחנו"_q, // anachnu
			u"שלי"_q, // sheli
			u"שלך"_q, // shelcha
			u"אותו"_q, // oto
			u"הזה"_q, // haze
			u"עכשיו"_q, // achshav
			u"אין"_q, // ein
			u"איך"_q, // eich
			u"למה"_q, // lama
			u"מהו"_q, // mahu
			u"הם"_q, // hem
			u"רק"_q, // rak
			u"יותר"_q, // yoter
			u"עוד"_q, // od
			u"טוב"_q, // tov
		}) {
			list.emplace(word);
		}
		return list;
	}();
	return result;
}

void CountWords(const QString &text, base::flat_map<QString, int> &words) {
	static const auto split = QRegularExpression(
		u"[^\\p{L}\\p{N}']+"_q,
		QRegularExpression::UseUnicodePropertiesOption);
	const auto &stop = StopWords();
	for (const auto &part : text.toLower().split(split, Qt::SkipEmptyParts)) {
		if (part.size() < 3 || part.size() > 30 || stop.contains(part)) {
			continue;
		}
		auto digits = true;
		for (const auto ch : part) {
			if (!ch.isDigit()) {
				digits = false;
				break;
			}
		}
		if (!digits) {
			++words[part];
		}
	}
}

[[nodiscard]] QString Duration(TimeId seconds) {
	if (seconds < 60) {
		return u"%1 s"_q.arg(seconds);
	} else if (seconds < 3600) {
		return Opal::Tr(u"%1 min"_q).arg(seconds / 60);
	}
	const auto hours = seconds / 3600;
	const auto minutes = (seconds % 3600) / 60;
	return minutes ? Opal::Tr(u"%1 h %2 min"_q).arg(hours).arg(minutes)
		: u"%1 h"_q.arg(hours);
}

[[nodiscard]] TimeId Median(std::vector<TimeId> values) {
	if (values.empty()) {
		return 0;
	}
	const auto middle = values.begin() + values.size() / 2;
	std::nth_element(values.begin(), middle, values.end());
	return *middle;
}

void AddLine(
		not_null<Ui::VerticalLayout*> container,
		const QString &left,
		const QString &right) {
	const auto line = container->add(
		object_ptr<Ui::RpWidget>(container),
		st::boxRowPadding + QMargins(0, 3, 0, 3));
	const auto l = Ui::CreateChild<Ui::FlatLabel>(
		line,
		left,
		st::defaultFlatLabel);
	const auto r = Ui::CreateChild<Ui::FlatLabel>(
		line,
		right,
		st::defaultFlatLabel);
	r->setTextColorOverride(st::windowSubTextFg->c);
	line->resize(line->width(), l->height());
	rpl::combine(
		line->widthValue(),
		r->widthValue()
	) | rpl::on_next([=](int width, int rightWidth) {
		const auto skip = st::normalFont->spacew * 2;
		l->resizeToWidth(std::max(width - rightWidth - skip, 1));
		l->moveToLeft(0, 0, width);
		r->moveToRight(0, 0, width);
	}, line->lifetime());
}

void AddHeader(
		not_null<Ui::VerticalLayout*> container,
		const QString &text) {
	container->add(
		object_ptr<Ui::FlatLabel>(
			container,
			text,
			st::boxDividerLabel),
		st::boxRowPadding + QMargins(0, 12, 0, 4));
}

void AddHeatmap(
		not_null<Ui::VerticalLayout*> container,
		std::array<std::array<int, 24>, 7> cells) {
	auto max = 0;
	for (const auto &row : cells) {
		for (const auto value : row) {
			max = std::max(max, value);
		}
	}
	const auto labelWidth = st::normalFont->width(Opal::Tr(u"Wed"_q))
		+ st::normalFont->spacew * 2;
	const auto cell = style::ConvertScale(14);
	const auto header = st::normalFont->height;
	const auto widget = container->add(
		object_ptr<Ui::RpWidget>(container),
		st::boxRowPadding);
	widget->resize(widget->width(), header + cell * 7 + 7);
	widget->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(widget);
		PainterHighQualityEnabler hq(p);
		const auto width = (widget->width() - labelWidth) / 24.;
		static const auto days = std::array<QString, 7>{
			Opal::Tr(u"Mon"_q), Opal::Tr(u"Tue"_q), Opal::Tr(u"Wed"_q), Opal::Tr(u"Thu"_q),
			Opal::Tr(u"Fri"_q), Opal::Tr(u"Sat"_q), Opal::Tr(u"Sun"_q),
		};
		p.setFont(st::normalFont);
		p.setPen(st::windowSubTextFg);
		for (const auto hour : { 0, 6, 12, 18 }) {
			p.drawText(
				QPointF(labelWidth + hour * width, st::normalFont->ascent),
				QString::number(hour));
		}
		const auto empty = st::windowBgOver->c;
		const auto full = st::windowActiveTextFg->c;
		for (auto day = 0; day != 7; ++day) {
			const auto top = header + day * (cell + 1);
			p.setPen(st::windowSubTextFg);
			p.drawText(
				QPointF(0, top + (cell + st::normalFont->ascent) / 2. - 1),
				days[day]);
			p.setPen(Qt::NoPen);
			for (auto hour = 0; hour != 24; ++hour) {
				const auto value = cells[day][hour];
				const auto ratio = max ? (value / float64(max)) : 0.;
				p.setBrush(value
					? anim::color(empty, full, 0.15 + 0.85 * ratio)
					: empty);
				p.drawRoundedRect(
					QRectF(
						labelWidth + hour * width + 1,
						top,
						width - 2,
						cell),
					2,
					2);
			}
		}
	}, widget->lifetime());
}

void FillResults(
		not_null<Ui::VerticalLayout*> container,
		not_null<Main::Session*> session,
		not_null<PeerData*> peer,
		const State &state) {
	auto messages = state.messages;
	ranges::sort(messages, ranges::less(), &Message::date);

	auto heatmap = std::array<std::array<int, 24>, 7>{};
	auto senders = base::flat_map<PeerId, int>();
	auto gaps = base::flat_map<PeerId, std::vector<TimeId>>();
	for (auto i = 0; i != int(messages.size()); ++i) {
		const auto &message = messages[i];
		const auto local = QDateTime::fromSecsSinceEpoch(
			message.date).toLocalTime();
		++heatmap[local.date().dayOfWeek() - 1][local.time().hour()];
		++senders[message.from];
		if (i > 0) {
			const auto &previous = messages[i - 1];
			const auto gap = message.date - previous.date;
			if (previous.from != message.from
				&& gap >= 0
				&& gap <= kMaxReplyGap) {
				gaps[message.from].push_back(gap);
			}
		}
	}
	const auto name = [&](PeerId id) {
		const auto found = session->data().peerLoaded(id);
		return found ? found->name() : Opal::Tr(u"Deleted account"_q);
	};

	auto summary = Opal::Tr(u"Read %1 messages"_q).arg(
		Lang::FormatCountDecimal(int(messages.size())));
	if (!messages.empty()) {
		summary += Opal::Tr(u", from %1 to %2"_q).arg(
			Ui::FormatDateTime(QDateTime::fromSecsSinceEpoch(
				messages.front().date)).section(' ', 0, 0),
			Ui::FormatDateTime(QDateTime::fromSecsSinceEpoch(
				messages.back().date)).section(' ', 0, 0));
	}
	if (!state.note.isEmpty()) {
		summary += u". "_q + state.note;
	}
	container->add(
		object_ptr<Ui::FlatLabel>(
			container,
			summary + '.',
			st::boxLabel),
		st::boxRowPadding + QMargins(0, 0, 0, 4));
	if (messages.empty()) {
		return;
	}

	AddHeader(container, Opal::Tr(u"When messages are sent"_q));
	AddHeatmap(container, heatmap);

	auto top = std::vector<std::pair<PeerId, int>>();
	for (const auto &[id, count] : senders) {
		top.emplace_back(id, count);
	}
	ranges::sort(top, ranges::greater(), &std::pair<PeerId, int>::second);
	if (top.size() > 1 || !peer->isUser()) {
		AddHeader(container, Opal::Tr(u"Who writes most"_q));
		const auto total = int(messages.size());
		for (auto i = 0; i != std::min(int(top.size()), kTopSenders); ++i) {
			const auto &[id, count] = top[i];
			AddLine(
				container,
				name(id),
				u"%1 · %2%"_q.arg(
					Lang::FormatCountDecimal(count),
					QString::number(count * 100 / std::max(total, 1))));
		}
	}

	auto words = std::vector<std::pair<QString, int>>();
	words.reserve(state.words.size());
	for (const auto &[word, count] : state.words) {
		words.emplace_back(word, count);
	}
	ranges::sort(words, ranges::greater(), &std::pair<QString, int>::second);
	if (!words.empty()) {
		AddHeader(container, Opal::Tr(u"Most used words"_q));
		auto list = QStringList();
		for (auto i = 0; i != std::min(int(words.size()), kTopWords); ++i) {
			list.push_back(u"%1 (%2)"_q.arg(
				words[i].first,
				Lang::FormatCountDecimal(words[i].second)));
		}
		container->add(
			object_ptr<Ui::FlatLabel>(
				container,
				list.join(u", "_q),
				st::boxLabel),
			st::boxRowPadding);
	}

	auto replies = std::vector<std::pair<PeerId, TimeId>>();
	for (auto i = 0; i != std::min(int(top.size()), kTopSenders); ++i) {
		const auto id = top[i].first;
		const auto j = gaps.find(id);
		if (j != gaps.end() && j->second.size() >= 3) {
			replies.emplace_back(id, Median(j->second));
		}
	}
	if (!replies.empty()) {
		AddHeader(container, Opal::Tr(u"Typical reply time (median)"_q));
		for (const auto &[id, median] : replies) {
			AddLine(container, name(id), Duration(median));
		}
	}
}

} // namespace

void ShowDeepStatsBox(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		const auto session = &peer->session();
		const auto state = box->lifetime().make_state<State>();
		box->setTitle(rpl::single(Opal::Tr(u"Deep stats"_q)));
		box->setWidth(st::boxWideWidth);
		box->setMaxHeight(st::boxMaxListHeight + style::ConvertScale(120));
		const auto content = box->addRow(
			object_ptr<Ui::VerticalLayout>(box),
			style::margins());
		const auto progress = content->add(
			object_ptr<Ui::FlatLabel>(
				content,
				Opal::Tr(u"Reading messages..."_q),
				st::boxLabel),
			st::boxRowPadding);
		const auto weak = base::make_weak(box);

		const auto finish = [=] {
			if (state->finished) {
				return;
			}
			state->finished = true;
			delete progress;
			content->add(
				object_ptr<Ui::FlatLabel>(
					content,
					peer->name(),
					st::boxTitle),
				st::boxRowPadding + QMargins(0, 0, 0, 4));
			FillResults(content, session, peer, *state);
			content->resizeToWidth(content->width());
			box->clearButtons();
			box->addButton(rpl::single(Opal::Tr(u"Save as image"_q)), [=] {
				const auto image = Ui::GrabWidget(
					content,
					QRect(),
					st::boxBg->c);
				FileDialog::GetWritePath(
					box.get(),
					Opal::Tr(u"Save stats"_q),
					Opal::Tr(u"PNG image (*.png)"_q),
					u"opal-stats.png"_q,
					crl::guard(box, [=](QString &&path) {
						if (!path.isEmpty() && image.save(path, "PNG")) {
							controller->showToast(Opal::Tr(u"Stats saved."_q));
						}
					}));
			});
			box->addButton(tr::lng_close(), [=] { box->closeBox(); });
		};

		const auto request = std::make_shared<Fn<void()>>();
		*request = [=] {
			if (state->stopped || state->total >= kCap) {
				if (state->total >= kCap) {
					state->note = Opal::Tr(u"Stopped at the %1 newest"_q).arg(
						Lang::FormatCountDecimal(kCap));
				}
				finish();
				return;
			}
			session->api().request(MTPmessages_GetHistory(
				peer->input(),
				MTP_int(state->offset.bare),
				MTP_int(0),
				MTP_int(0),
				MTP_int(kPage),
				MTP_int(0),
				MTP_int(0),
				MTP_long(0)
			)).done(crl::guard(weak, [=](const MTPmessages_Messages &result) {
				auto received = 0;
				result.match([](const MTPDmessages_messagesNotModified &) {
				}, [&](const auto &data) {
					session->data().processUsers(data.vusers());
					session->data().processChats(data.vchats());
					for (const auto &message : data.vmessages().v) {
						++received;
						message.match([&](const MTPDmessage &data) {
							const auto id = MsgId(data.vid().v);
							if (!state->offset || id < state->offset) {
								state->offset = id;
							}
							auto from = peer->id;
							if (const auto fromId = data.vfrom_id()) {
								from = peerFromMTP(*fromId);
							} else if (data.is_out()) {
								from = session->userPeerId();
							}
							state->messages.push_back({
								.date = data.vdate().v,
								.from = from,
							});
							CountWords(qs(data.vmessage()), state->words);
						}, [&](const auto &data) {
							const auto id = MsgId(data.vid().v);
							if (!state->offset || id < state->offset) {
								state->offset = id;
							}
						});
					}
				});
				state->total += received;
				if (!received) {
					finish();
					return;
				}
				progress->setText(Opal::Tr(u"Reading messages... %1"_q).arg(
					Lang::FormatCountDecimal(int(state->messages.size()))));
				(*request)();
			})).fail(crl::guard(weak, [=](const MTP::Error &error) {
				state->note = error.type().startsWith(u"FLOOD_WAIT"_q)
					? Opal::Tr(u"Telegram asked to slow down, so these are the "
						"newest messages only"_q)
					: Opal::Tr(u"Stopped early (%1)"_q).arg(error.type());
				finish();
			})).send();
		};
		box->addButton(rpl::single(Opal::Tr(u"Stop and show"_q)), [=] {
			state->stopped = true;
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
		box->boxClosing() | rpl::on_next([=] {
			state->stopped = true;
			*request = nullptr;
		}, box->lifetime());
		(*request)();
	}));
}

} // namespace Opal
