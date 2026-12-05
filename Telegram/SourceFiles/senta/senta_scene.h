/*
This file is part of Herogram, a Telegram Desktop fork.
*/
#pragma once

class QPainter;
class QWidget;

namespace Senta {

enum class PanelGlowEdge {
	None,
	Top,
	Bottom,
	Left,
	Right,
};

void PaintChatBackground(
	not_null<QWidget*> widget,
	QPainter &p,
	QSize fillSize,
	QRect clip);

void PaintEmptyChatOverlay(
	not_null<QWidget*> widget,
	QPainter &p,
	QRect area);

void PaintOpenChatOverlay(
	not_null<QWidget*> widget,
	QPainter &p,
	QRect area);

void PaintDialogsOverlay(
	not_null<QWidget*> widget,
	QPainter &p,
	QRect clip,
	int viewportHeight);

void PaintPanelGlow(
	not_null<QWidget*> widget,
	QPainter &p,
	QRect area,
	PanelGlowEdge edge = PanelGlowEdge::None);

void PaintRoundedGlassCard(
	not_null<QWidget*> widget,
	QPainter &p,
	QRect area,
	int radius = 12);

void PaintPlayerVisualizer(
	not_null<QWidget*> widget,
	QPainter &p,
	QRect area);

void PaintVerticalVisualizer(
	not_null<QWidget*> widget,
	QPainter &p,
	QRect area);

} // namespace Senta
