/*
This file is part of Herogram, a Telegram Desktop fork.
*/
#pragma once

class QPainter;
class QWidget;

namespace Senta {

void PaintChatBackground(
	not_null<QWidget*> widget,
	QPainter &p,
	QSize fillSize,
	QRect clip);

void PaintEmptyChatOverlay(
	not_null<QWidget*> widget,
	QPainter &p,
	QRect area);

void PaintDialogsOverlay(
	not_null<QWidget*> widget,
	QPainter &p,
	QRect clip,
	int viewportHeight);

void PaintPlayerVisualizer(
	not_null<QWidget*> widget,
	QPainter &p,
	QRect area);

} // namespace Senta
