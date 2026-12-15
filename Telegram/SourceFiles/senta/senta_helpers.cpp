/*
This file is part of Aether, a Telegram Desktop fork.
*/
#include "senta/senta_helpers.h"

#include "apiwrap.h"
#include "base/unixtime.h"
#include "boxes/abstract_box.h"
#include "data/data_channel.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_histories.h"
#include "data/data_media_types.h"
#include "data/data_photo_media.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "history/history_unread_things.h"
#include "lang/lang_instance.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "senta/senta_settings.h"
#include "settings.h"
#include "ui/boxes/confirm_box.h"
#include "ui/layers/generic_box.h"
#include "ui/layers/show.h"
#include "ui/vertical_list.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/popup_menu.h"

#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QStandardPaths>

#include <algorithm>
#include <deque>
#include <map>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Senta {
namespace {

constexpr auto kMaxTrackedMessages = 600;
constexpr auto kMaxVersionsPerMessage = 30;

struct ForceReadState {
	std::mutex mutex;
	std::unordered_map<uint64, int> counts;
};

ForceReadState &GlobalForceReadState() {
	static ForceReadState state;
	return state;
}

void BeginForceRead(PeerId peerId) {
	auto &st = GlobalForceReadState();
	std::lock_guard<std::mutex> lock(st.mutex);
	st.counts[peerId.value]++;
}

void EndForceRead(PeerId peerId) {
	auto &st = GlobalForceReadState();
	std::lock_guard<std::mutex> lock(st.mutex);
	const auto it = st.counts.find(peerId.value);
	if (it != st.counts.end()) {
		if (--it->second <= 0) {
			st.counts.erase(it);
		}
	}
}

bool IsForceReadAllowed(PeerId peerId) {
	auto &st = GlobalForceReadState();
	std::lock_guard<std::mutex> lock(st.mutex);
	const auto it = st.counts.find(peerId.value);
	return (it != st.counts.end()) && (it->second > 0);
}

struct EditEntry {
	QString text;
	TimeId versionDate = 0;
	TimeId editDate = 0;
};

struct EditHistoryStore {
	std::mutex mutex;
	bool loaded = false;
	std::deque<QString> order;
	std::map<QString, std::vector<EditEntry>> entries;
};

EditHistoryStore &GlobalEditHistoryStore() {
	static EditHistoryStore store;
	return store;
}

QString HistoryStoragePath() {
	return cWorkingDir() + u"tdata/aether_edit_history.json"_q;
}

QString MsgStorageKey(FullMsgId id) {
	return QString::number(id.peer.value)
		+ QChar(':')
		+ QString::number(id.msg.bare);
}

void EnsureEditHistoryLoadedLocked(EditHistoryStore &store) {
	if (store.loaded) {
		return;
	}
	store.loaded = true;
	QFile file(HistoryStoragePath());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto doc = QJsonDocument::fromJson(file.readAll());
	file.close();
	if (!doc.isObject()) {
		return;
	}
	const auto root = doc.object();
	const auto orderArr = root[u"order"_q].toArray();
	const auto itemsObj = root[u"items"_q].toObject();
	for (const auto &v : orderArr) {
		const auto key = v.toString();
		if (key.isEmpty() || !itemsObj.contains(key)) {
			continue;
		}
		const auto arr = itemsObj[key].toArray();
		std::vector<EditEntry> list;
		list.reserve(arr.size());
		for (const auto &itemVal : arr) {
			const auto o = itemVal.toObject();
			list.push_back(EditEntry{
				.text = o[u"t"_q].toString(),
				.versionDate = TimeId(o[u"d"_q].toInteger()),
				.editDate = TimeId(o[u"e"_q].toInteger()),
			});
		}
		if (!list.empty()) {
			store.order.push_back(key);
			store.entries.emplace(key, std::move(list));
		}
	}
}

void SaveEditHistoryLocked(const EditHistoryStore &store) {
	const auto path = HistoryStoragePath();
	QDir().mkpath(QFileInfo(path).absolutePath());
	QJsonArray orderArr;
	QJsonObject itemsObj;
	for (const auto &key : store.order) {
		const auto it = store.entries.find(key);
		if (it == store.entries.end() || it->second.empty()) {
			continue;
		}
		orderArr.append(key);
		QJsonArray arr;
		for (const auto &e : it->second) {
			QJsonObject o;
			o[u"t"_q] = e.text;
			o[u"d"_q] = qint64(e.versionDate);
			o[u"e"_q] = qint64(e.editDate);
			arr.append(o);
		}
		itemsObj[key] = arr;
	}
	QJsonObject root;
	root[u"order"_q] = orderArr;
	root[u"items"_q] = itemsObj;
	QFile file(path);
	if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
		file.close();
	}
}

QString FormatTimestamp(TimeId ts) {
	if (ts <= 0) {
		return QString();
	}
	const auto dt = base::unixtime::parse(ts);
	const auto fmt = CurrentSettings().showSecondsInTime
		? u"dd.MM.yyyy HH:mm:ss"_q
		: u"dd.MM.yyyy HH:mm"_q;
	return dt.toString(fmt);
}

struct SavedTtlStore {
	std::mutex mutex;
	std::unordered_set<uint64> keys;
};

SavedTtlStore &GlobalSavedTtlStore() {
	static SavedTtlStore store;
	return store;
}

uint64 PackTtlMsgKey(FullMsgId id) {
	return (uint64(id.peer.value) * 11400714819323198485ULL) ^ uint64(id.msg.bare);
}

QString DisappearingSaveDir() {
	auto base = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
	if (base.isEmpty()) {
		base = cWorkingDir();
	}
	return QDir(base).filePath(u"Aether/Disappearing"_q);
}

QString GuessExtensionForDocument(not_null<DocumentData*> document) {
	const auto name = document->filename();
	const auto dot = name.lastIndexOf(QChar('.'));
	if (dot > 0 && dot < name.size() - 1) {
		const auto ext = name.mid(dot + 1).toLower();
		if (ext.size() <= 5) {
			return ext;
		}
	}
	const auto mime = document->mimeString().toLower();
	if (mime.contains(u"mp4"_q)) return u"mp4"_q;
	if (mime.contains(u"webm"_q)) return u"webm"_q;
	if (mime.contains(u"gif"_q)) return u"gif"_q;
	if (mime.contains(u"png"_q)) return u"png"_q;
	if (mime.contains(u"webp"_q)) return u"webp"_q;
	if (mime.contains(u"ogg"_q)) return u"ogg"_q;
	return document->isVideoFile() ? u"mp4"_q : u"bin"_q;
}

} // namespace

bool IsRussianLanguage() {
	const auto &lang = Lang::GetInstance();
	const auto isRu = [](const QString &code) {
		const auto low = code.toLower();
		return low == u"ru"_q
			|| low.startsWith(u"ru-"_q)
			|| low.startsWith(u"ru_"_q);
	};
	return isRu(lang.id()) || isRu(lang.baseId());
}

bool ShouldBlockRead(PeerId peerId) {
	return CurrentSettings().ghostReadMessages && !IsForceReadAllowed(peerId);
}

bool ShouldBlockStoryRead() {
	return CurrentSettings().ghostReadStories;
}

void ForceMarkHistoryRead(
		not_null<History*> history,
		std::shared_ptr<Ui::Show> show) {
	const auto peer = history->peer;
	if (!peer || peer->isSelf()) {
		return;
	}
	auto tillId = history->inboxReadTillId();
	if (const auto last = history->lastServerMessage()) {
		if (last->id > tillId) {
			tillId = last->id;
		}
	}
	if (tillId <= 0) {
		return;
	}

	const auto peerId = peer->id;
	BeginForceRead(peerId);
	const auto release = [=] {
		EndForceRead(peerId);
	};

	if (const auto channel = peer->asChannel()) {
		history->session().api().request(MTPchannels_ReadHistory(
			channel->inputChannel(),
			MTP_int(tillId)
		)).done(release).fail(release).send();
	} else {
		history->session().api().request(MTPmessages_ReadHistory(
			peer->input(),
			MTP_int(tillId)
		)).done([=](const MTPmessages_AffectedMessages &result) {
			history->session().api().applyAffectedMessages(peer, result);
			release();
		}).fail(release).send();
	}

	if (history->unreadMentions().has()) {
		using Flag = MTPmessages_ReadMentions::Flag;
		history->session().api().request(MTPmessages_ReadMentions(
			MTP_flags(Flag(0)),
			peer->input(),
			MTP_int(0)
		)).done([=](const MTPmessages_AffectedHistory &result) {
			history->session().api().applyAffectedHistory(peer, result);
			history->clearUnreadMentionsFor(MsgId(0));
		}).send();
	}

	if (history->unreadReactions().has()) {
		using Flag = MTPmessages_ReadReactions::Flag;
		history->session().api().request(MTPmessages_ReadReactions(
			MTP_flags(Flag(0)),
			peer->input(),
			MTP_int(0),
			MTPInputPeer()
		)).done([=](const MTPmessages_AffectedHistory &result) {
			history->session().api().applyAffectedHistory(peer, result);
			history->clearUnreadReactionsFor(MsgId(0), nullptr);
		}).send();
	}

	if (show) {
		show->showToast(IsRussianLanguage()
			? u"Отмечено прочитанным"_q
			: u"Marked as read"_q);
	}
}

void RecordMessageEdit(
		FullMsgId id,
		const QString &oldText,
		const QString &newText,
		TimeId prevDate,
		TimeId editDate) {
	if (!CurrentSettings().saveEditHistory || !id || !IsServerMsgId(id.msg)) {
		return;
	}
	if (oldText == newText) {
		return;
	}
	const auto key = MsgStorageKey(id);
	const auto effectiveEditDate = (editDate > 0)
		? editDate
		: base::unixtime::now();

	auto &store = GlobalEditHistoryStore();
	std::lock_guard<std::mutex> lock(store.mutex);
	EnsureEditHistoryLoadedLocked(store);

	auto &list = store.entries[key];
	if (!list.empty()
		&& list.back().text == oldText
		&& list.back().editDate == effectiveEditDate) {
		return;
	}
	list.push_back(EditEntry{
		.text = oldText,
		.versionDate = prevDate,
		.editDate = effectiveEditDate,
	});
	while (int(list.size()) > kMaxVersionsPerMessage) {
		list.erase(list.begin());
	}

	store.order.erase(
		std::remove(store.order.begin(), store.order.end(), key),
		store.order.end());
	store.order.push_back(key);

	while (int(store.order.size()) > kMaxTrackedMessages) {
		const auto oldest = store.order.front();
		store.order.pop_front();
		store.entries.erase(oldest);
	}

	SaveEditHistoryLocked(store);
}

bool HasEditHistory(FullMsgId id) {
	if (!id || !IsServerMsgId(id.msg)) {
		return false;
	}
	const auto key = MsgStorageKey(id);
	auto &store = GlobalEditHistoryStore();
	std::lock_guard<std::mutex> lock(store.mutex);
	EnsureEditHistoryLoadedLocked(store);
	const auto it = store.entries.find(key);
	return (it != store.entries.end()) && !it->second.empty();
}

void AddEditHistoryAction(
		not_null<Ui::PopupMenu*> menu,
		HistoryItem *item,
		std::shared_ptr<Ui::Show> show) {
	if (!item || !show || !CurrentSettings().saveEditHistory) {
		return;
	}
	if (!HasEditHistory(item->fullId())) {
		return;
	}
	const auto itemId = item->fullId();
	const auto owner = &item->history()->owner();
	const auto title = IsRussianLanguage()
		? u"История изменений"_q
		: u"Edit History"_q;
	menu->addAction(title, [=] {
		if (const auto fresh = owner->message(itemId)) {
			ShowEditHistoryBox(show, fresh);
		}
	}, &st::menuIconInfo);
}

void ShowEditHistoryBox(
		std::shared_ptr<Ui::Show> show,
		not_null<HistoryItem*> item) {
	if (!show) {
		return;
	}
	std::vector<EditEntry> history;
	{
		auto &store = GlobalEditHistoryStore();
		std::lock_guard<std::mutex> lock(store.mutex);
		EnsureEditHistoryLoadedLocked(store);
		const auto it = store.entries.find(MsgStorageKey(item->fullId()));
		if (it != store.entries.end()) {
			history = it->second;
		}
	}
	if (history.empty()) {
		return;
	}

	const auto ru = IsRussianLanguage();
	const auto currentText = item->originalText().text;
	const auto edited = item->Get<HistoryMessageEdited>();
	const auto currentEditDate = edited ? edited->date : item->date();

	show->showBox(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(ru
			? u"История изменений"_q
			: u"Edit History"_q));
		box->setWidth(st::boxWideWidth);

		const auto addEntry = [&](
				const QString &header,
				const QString &body,
				bool addDivider) {
			box->addRow(
				object_ptr<Ui::FlatLabel>(
					box,
					header,
					st::boxDividerLabel),
				style::margins(
					st::boxRowPadding.left(),
					st::defaultVerticalListSkip,
					st::boxRowPadding.right(),
					st::defaultVerticalListSkip / 2));
			const auto bodyLabel = box->addRow(
				object_ptr<Ui::FlatLabel>(
					box,
					body.isEmpty()
						? (ru ? u"(без текста)"_q : u"(empty text)"_q)
						: body,
					st::boxLabel),
				style::margins(
					st::boxRowPadding.left(),
					0,
					st::boxRowPadding.right(),
					st::defaultVerticalListSkip));
			bodyLabel->setSelectable(true);
			if (addDivider) {
				Ui::AddDivider(box->verticalLayout());
			}
		};

		for (auto i = 0; i < int(history.size()); ++i) {
			const auto &e = history[i];
			const auto baseLabel = (i == 0)
				? (ru ? u"Оригинал"_q : u"Original"_q)
				: ((ru ? u"Версия "_q : u"Version "_q) + QString::number(i + 1));
			const auto ts = FormatTimestamp(e.editDate);
			const auto header = ts.isEmpty()
				? baseLabel
				: (baseLabel
					+ u" · "_q
					+ (ru ? u"изменено "_q : u"edited "_q)
					+ ts);
			addEntry(header, e.text, true);
		}

		const auto curTs = FormatTimestamp(currentEditDate);
		const auto curHeader = curTs.isEmpty()
			? (ru ? u"Текущая версия"_q : u"Current version"_q)
			: ((ru ? u"Текущая версия · "_q : u"Current version · "_q) + curTs);
		addEntry(curHeader, currentText, false);

		box->addButton(tr::lng_close(), [=] {
			box->closeBox();
		});
	}));
}

void TrySaveDisappearingMedia(
		HistoryItem *item,
		Data::PhotoMedia *photoMedia,
		DocumentData *document,
		Data::DocumentMedia *documentMedia) {
	if (!CurrentSettings().saveDisappearingMedia || !item) {
		return;
	}
	const auto media = item->media();
	if (!media || !media->ttlSeconds()) {
		return;
	}
	const auto id = item->fullId();
	if (!id) {
		return;
	}

	const auto packed = PackTtlMsgKey(id);
	{
		auto &store = GlobalSavedTtlStore();
		std::lock_guard<std::mutex> lock(store.mutex);
		if (store.keys.contains(packed)) {
			return;
		}
	}

	const auto dirPath = DisappearingSaveDir();
	const auto stamp = QDateTime::currentDateTime().toString(u"yyyyMMdd_HHmmss"_q);
	const auto prefix = u"aether_ttl_%1_%2_%3."_q
		.arg(id.peer.value)
		.arg(id.msg.bare)
		.arg(stamp);

	bool saved = false;
	if (document && documentMedia && documentMedia->loaded()) {
		QDir().mkpath(dirPath);
		const auto destPath = QDir(dirPath).filePath(
			prefix + GuessExtensionForDocument(document));
		const auto bytes = documentMedia->bytes();
		if (!bytes.isEmpty()) {
			QFile out(destPath);
			if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)
				&& out.write(bytes) == bytes.size()
				&& out.flush()) {
				out.close();
				saved = true;
			}
		} else {
			const auto &location = document->location(true);
			if (location.accessEnable()) {
				if (!location.name().isEmpty() && QFile::exists(location.name())) {
					QFile::remove(destPath);
					saved = QFile::copy(location.name(), destPath);
				}
				location.accessDisable();
			}
		}
	} else if (photoMedia && photoMedia->loaded()) {
		QDir().mkpath(dirPath);
		const auto destPath = QDir(dirPath).filePath(prefix + u"jpg"_q);
		saved = photoMedia->saveToFile(destPath);
	}

	if (saved) {
		auto &store = GlobalSavedTtlStore();
		std::lock_guard<std::mutex> lock(store.mutex);
		if (store.keys.size() > 500) {
			store.keys.clear();
		}
		store.keys.insert(packed);
	}
}

void ConfirmOutgoingCall(
		not_null<UserData*> user,
		bool video,
		Fn<void()> onConfirm) {
	const auto ru = IsRussianLanguage();
	const auto name = user->name();
	const auto title = video
		? (ru ? u"Видеозвонок?"_q : u"Start video call?"_q)
		: (ru ? u"Позвонить?"_q : u"Start voice call?"_q);
	const auto text = ru
		? (video
			? (u"Начать видеозвонок с "_q + name + u"?"_q)
			: (u"Позвонить пользователю "_q + name + u"?"_q))
		: (video
			? (u"Do you want to start a video call with "_q + name + u"?"_q)
			: (u"Do you want to call "_q + name + u"?"_q));
	Ui::show(Ui::MakeConfirmBox({
		.text = text,
		.confirmed = [cb = std::move(onConfirm)](Fn<void()> close) {
			close();
			if (cb) {
				cb();
			}
		},
		.confirmText = ru ? u"Позвонить"_q : u"Call"_q,
		.title = title,
	}));
}

} // namespace Senta
