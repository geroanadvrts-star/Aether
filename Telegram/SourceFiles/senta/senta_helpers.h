/*
This file is part of Aether, a Telegram Desktop fork.
*/
#pragma once

#include <QtCore/QString>
#include <memory>

class DocumentData;
class History;
class HistoryItem;
class UserData;

namespace Data {
class DocumentMedia;
class PhotoMedia;
} // namespace Data

namespace Ui {
class PopupMenu;
class Show;
} // namespace Ui

namespace Senta {

[[nodiscard]] bool IsRussianLanguage();

// Ghost reading (messages & stories)
[[nodiscard]] bool ShouldBlockRead(PeerId peerId);
[[nodiscard]] bool ShouldBlockStoryRead();
void ForceMarkHistoryRead(
	not_null<History*> history,
	std::shared_ptr<Ui::Show> show);

// Message edit history
void RecordMessageEdit(
	FullMsgId id,
	const QString &oldText,
	const QString &newText,
	TimeId prevDate,
	TimeId editDate);
[[nodiscard]] bool HasEditHistory(FullMsgId id);
void AddEditHistoryAction(
	not_null<Ui::PopupMenu*> menu,
	HistoryItem *item,
	std::shared_ptr<Ui::Show> show);
void ShowEditHistoryBox(
	std::shared_ptr<Ui::Show> show,
	not_null<HistoryItem*> item);

// Disappearing (TTL) media auto-save
void TrySaveDisappearingMedia(
	HistoryItem *item,
	Data::PhotoMedia *photoMedia,
	DocumentData *document,
	Data::DocumentMedia *documentMedia);

// Call confirmation
void ConfirmOutgoingCall(
	not_null<UserData*> user,
	bool video,
	Fn<void()> onConfirm);

} // namespace Senta
