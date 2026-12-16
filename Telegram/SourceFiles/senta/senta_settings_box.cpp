/*
This file is part of Aether, a Telegram Desktop fork.
*/
#include "senta/senta_settings_box.h"

#include "lang/lang_instance.h"
#include "lang/lang_keys.h"
#include "senta/senta_changelog.h"
#include "senta/senta_dpi_proxy.h"
#include "senta/senta_settings.h"
#include "settings/settings_common.h"
#include "base/event_filter.h"
#include "ui/layers/generic_box.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/color_editor.h"
#include "ui/widgets/continuous_sliders.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/popup_menu.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "window/themes/window_theme.h"
#include "window/window_controller.h"

#include "styles/style_layers.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QFile>
#include <QtCore/QTimer>
#include <QtGui/QBitmap>
#include <QtGui/QColor>
#include <QtGui/QConicalGradient>
#include <QtGui/QCursor>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtWidgets/QFileDialog>

#include <cmath>

namespace Senta {
namespace {

template <typename Formatter>
void AddIntSlider(
		not_null<Ui::VerticalLayout*> container,
		const QString &title,
		int minValue,
		int maxValue,
		int step,
		int initialValue,
		Formatter &&formatValue,
		Fn<void(int)> onChanged) {
	container->add(
		object_ptr<Ui::FlatLabel>(
			container,
			title,
			st::defaultFlatLabel),
		st::settingsBigScalePadding);

	auto sliderRow = ::Settings::MakeSliderWithLabel(
		container,
		st::settingsScale,
		st::settingsScaleLabel,
		st::settingsScaleLabel.style.font->spacew * 2,
		st::settingsScaleLabel.style.font->width(u"250%"_q));
	const auto slider = sliderRow.slider;
	const auto label = sliderRow.label;
	label->setText(formatValue(initialValue));

	const auto count = ((maxValue - minValue) / step) + 1;
	const auto valueByIndex = [=](int index) {
		return minValue + index * step;
	};
	const auto clampedInitial = minValue
		+ (((std::clamp(initialValue, minValue, maxValue) - minValue) + step / 2) / step) * step;

	slider->setPseudoDiscrete(
		count,
		valueByIndex,
		clampedInitial,
		[=](int value) {
			label->setText(formatValue(value));
			onChanged(value);
		});

	container->add(std::move(sliderRow.widget), st::settingsBigScalePadding);
}

bool IsRussianUiLanguage() {
	const auto &lang = Lang::GetInstance();
	const auto isRu = [](const QString &code) {
		const auto low = code.toLower();
		return low == u"ru"_q
			|| low.startsWith(u"ru-"_q)
			|| low.startsWith(u"ru_"_q);
	};
	return isRu(lang.id()) || isRu(lang.baseId());
}

void AttachFullWindowShimmerBorder(not_null<Ui::GenericBox*> box) {
	constexpr auto kCornerRadius = 16.0;
	const auto attached = box->lifetime().make_state<bool>(false);
	const auto setupOnHost = [=] {
		if (*attached) {
			return;
		}
		auto *host = box->parentWidget() ? box->parentWidget() : static_cast<QWidget*>(box.get());
		if (!host) {
			return;
		}
		*attached = true;

		const auto borderOverlay = Ui::CreateChild<Ui::RpWidget>(host);
		borderOverlay->setAttribute(Qt::WA_TransparentForMouseEvents);
		borderOverlay->show();

		const auto clock = borderOverlay->lifetime().make_state<QElapsedTimer>();
		clock->start();
		const auto animTimer = borderOverlay->lifetime().make_state<QTimer>();
		animTimer->setInterval(16);
		QObject::connect(animTimer, &QTimer::timeout, borderOverlay, [=] {
			if (borderOverlay->isVisible()) {
				borderOverlay->update();
			}
		});
		animTimer->start();

		const auto syncGeometry = [=] {
			const auto size = host->size();
			if (size.width() <= 0 || size.height() <= 0) {
				return;
			}
			borderOverlay->setGeometry(QRect(QPoint(0, 0), size));
			borderOverlay->raise();

			QBitmap mask(size);
			mask.fill(Qt::color0);
			{
				QPainter mp(&mask);
				mp.setRenderHint(QPainter::Antialiasing, false);
				mp.setPen(Qt::NoPen);
				mp.setBrush(Qt::color1);
				mp.drawRoundedRect(
					QRectF(1.0, 1.0, size.width() - 2.0, size.height() - 2.0),
					kCornerRadius - 1.0,
					kCornerRadius - 1.0);
			}
			host->setMask(mask);
		};
		syncGeometry();

		base::install_event_filter(host, [=](not_null<QEvent*> e) {
			if (e->type() == QEvent::Resize || e->type() == QEvent::Show) {
				syncGeometry();
			}
			return base::EventFilterResult::Continue;
		});

		QObject::connect(box.get(), &QObject::destroyed, borderOverlay, [=] {
			borderOverlay->deleteLater();
		});

		borderOverlay->paintRequest(
		) | rpl::on_next([=] {
			const auto r = borderOverlay->rect();
			if (r.width() < 20 || r.height() < 20) {
				return;
			}
			const auto tSec = clock->elapsed() / 1000.0;
			const auto textCol = st::windowFg->c;
			const auto bright = textCol.lightness() < 128
				? textCol.lighter(165)
				: QColor(255, 255, 255);

			const auto rectF = QRectF(r).adjusted(1.0, 1.0, -1.0, -1.0);
			QPainterPath path;
			path.addRoundedRect(rectF, kCornerRadius - 1.0, kCornerRadius - 1.0);

			QConicalGradient grad(rectF.center(), std::fmod(tSec * 72.0, 360.0));
			auto cMid = textCol;
			cMid.setAlpha(220);
			auto cPeak = bright;
			cPeak.setAlpha(255);
			auto cSoft = textCol;
			cSoft.setAlpha(75);
			grad.setColorAt(0.00, cPeak);
			grad.setColorAt(0.18, cMid);
			grad.setColorAt(0.45, cSoft);
			grad.setColorAt(0.70, cMid);
			grad.setColorAt(0.88, cPeak);
			grad.setColorAt(1.00, cPeak);

			QPainter p(borderOverlay);
			p.setRenderHint(QPainter::Antialiasing, true);
			p.setBrush(Qt::NoBrush);

			auto haloCol = textCol;
			haloCol.setAlpha(45);
			p.setPen(QPen(haloCol, 5.0));
			p.drawPath(path);

			p.setPen(QPen(QBrush(grad), 2.8));
			p.drawPath(path);
		}, borderOverlay->lifetime());
	};

	box->sizeValue(
	) | rpl::on_next([=](QSize) {
		setupOnHost();
	}, box->lifetime());
}

void BuildChangelogBox(not_null<Ui::GenericBox*> box) {
	const auto russian = IsRussianUiLanguage();
	box->setTitle(rpl::single(russian
		? QString::fromUtf8("Журнал обновлений Aether")
		: u"Aether Update Logs"_q));
	box->setWidth(520);
	AttachFullWindowShimmerBorder(box);

	const auto container = box->verticalLayout();
	const auto &entries = ChangelogEntries();
	for (auto i = 0; i < int(entries.size()); ++i) {
		const auto &entry = entries[i];
		if (i > 0) {
			Ui::AddSkip(container, st::settingsCheckboxesSkip);
			Ui::AddDivider(container);
			Ui::AddSkip(container, st::settingsCheckboxesSkip);
		}
		Ui::AddSubsectionTitle(
			container,
			rpl::single(entry.version + u"  ·  "_q + entry.date));
		const auto &items = russian ? entry.itemsRu : entry.itemsEn;
		for (const auto &line : items) {
			container->add(
				object_ptr<Ui::FlatLabel>(
					container,
					u"• "_q + line,
					st::defaultFlatLabel),
				st::settingsCheckboxPadding);
		}
	}
	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	box->addButton(tr::lng_close(), [=] {
		box->closeBox();
	});
}

} // namespace

void BuildSettingsBox(
		not_null<Ui::GenericBox*> box,
		Window::Controller *window) {
	box->setTitle(rpl::single(u".senta Visuals"_q));
	box->setWidth(520);
	AttachFullWindowShimmerBorder(box);

	const auto state = box->lifetime().make_state<Settings>(CurrentSettings());
	const auto save = [=] {
		SaveSettings(*state);
	};

	const auto container = box->verticalLayout();

	struct ColorSwatchRow {
		Fn<void()> refresh;
	};
	const auto swatchRows = box->lifetime().make_state<std::vector<ColorSwatchRow>>();
	const auto syncPresetState = [=] {
		*state = CurrentSettings();
		for (const auto &row : *swatchRows) {
			row.refresh();
		}
	};

	::Settings::AddButtonWithIcon(
		container,
		rpl::single(u"Apply .senta Black Theme"_q),
		st::settingsButtonNoIcon)->setClickedCallback([=] {
		ApplyTheme(window);
		syncPresetState();
	});
	::Settings::AddButtonWithIcon(
		container,
		rpl::single(u"Apply .senta Gray Theme"_q),
		st::settingsButtonNoIcon)->setClickedCallback([=] {
		ApplyGrayTheme(window);
		syncPresetState();
	});
	::Settings::AddButtonWithIcon(
		container,
		rpl::single(u"Apply .senta White Theme"_q),
		st::settingsButtonNoIcon)->setClickedCallback([=] {
		ApplyLightTheme(window);
		syncPresetState();
	});
	::Settings::AddButtonWithIcon(
		container,
		rpl::single(IsRussianUiLanguage()
			? QString::fromUtf8("Журнал обновлений")
			: u"Update Logs / Changelog"_q),
		st::settingsButtonNoIcon)->setClickedCallback([=] {
		box->uiShow()->showBox(Box(BuildChangelogBox));
	});

	Ui::AddDivider(container);
	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddSubsectionTitle(container, rpl::single(u"Particles & Background"_q));

	const auto addToggle = [&](
			const QString &label,
			bool checked,
			Fn<void(bool)> handler) {
		const auto cb = container->add(
			object_ptr<Ui::Checkbox>(
				container,
				label,
				checked,
				st::settingsCheckbox),
			st::settingsCheckboxPadding);
		cb->checkedChanges(
		) | rpl::on_next([=](bool value) {
			handler(value);
			save();
		}, cb->lifetime());
		return cb;
	};

	addToggle(u"Enable .senta visuals"_q, state->enabled, [=](bool v) {
		state->enabled = v;
	});
	addToggle(u"Show cosmic background in chats"_q, state->showParticlesInChat, [=](bool v) {
		state->showParticlesInChat = v;
	});
	addToggle(u"Keep visualizer in open chats"_q, state->showVisualizerInChat, [=](bool v) {
		state->showVisualizerInChat = v;
	});
	addToggle(u"Show .senta watermark in open chats"_q, state->showLogoInOpenChat, [=](bool v) {
		state->showLogoInOpenChat = v;
	});
	addToggle(u"Subtle stars in chat list"_q, state->showParticlesInDialogs, [=](bool v) {
		state->showParticlesInDialogs = v;
	});
	addToggle(u"Animated UI panel glow"_q, state->uiGlowEnabled, [=](bool v) {
		state->uiGlowEnabled = v;
	});
	addToggle(u"Cursor repulsion"_q, state->mouseInteract, [=](bool v) {
		state->mouseInteract = v;
	});
	addToggle(u"Show .senta emblem on empty screen"_q, state->logoEnabled, [=](bool v) {
		state->logoEnabled = v;
	});

	const auto logoField = box->addRow(object_ptr<Ui::InputField>(
		container,
		st::defaultInputField,
		Ui::InputField::Mode::NoNewlines,
		rpl::single(u"Emblem text"_q),
		state->logoText));
	logoField->changes(
	) | rpl::on_next([=] {
		const auto trimmed = logoField->getLastText().trimmed();
		state->logoText = trimmed.isEmpty() ? u".senta"_q : trimmed;
		save();
	}, logoField->lifetime());

	Ui::AddSkip(container, st::settingsCheckboxesSkip);

	const auto formatCount = [](int v) { return QString::number(v); };
	const auto formatPercent = [](int v) { return QString::number(v) + '%'; };

	AddIntSlider(
		container,
		u"Particle count"_q,
		10,
		250,
		5,
		state->particleCount,
		formatCount,
		[=](int v) { state->particleCount = v; save(); });

	AddIntSlider(
		container,
		u"Particle speed"_q,
		10,
		150,
		5,
		state->particleSpeed,
		formatCount,
		[=](int v) { state->particleSpeed = v; save(); });

	AddIntSlider(
		container,
		u"Particle size"_q,
		50,
		200,
		5,
		state->particleSize,
		formatPercent,
		[=](int v) { state->particleSize = v; save(); });

	AddIntSlider(
		container,
		u"Background glow"_q,
		0,
		100,
		5,
		state->bgGlowIntensity,
		formatPercent,
		[=](int v) { state->bgGlowIntensity = v; save(); });

	AddIntSlider(
		container,
		u"Emblem glow"_q,
		0,
		100,
		5,
		state->logoGlowIntensity,
		formatPercent,
		[=](int v) { state->logoGlowIntensity = v; save(); });

	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddDivider(container);
	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddSubsectionTitle(container, rpl::single(u"Cursor Effect"_q));

	const auto cursorEffectName = [](CursorEffect effect) -> QString {
		switch (effect) {
		case CursorEffect::None: return u"None"_q;
		case CursorEffect::AntigravityHalo: return u"Antigravity Halo"_q;
		case CursorEffect::ConstellationWeb: return u"Constellation Web"_q;
		case CursorEffect::OrbitalVortex: return u"Orbital Vortex"_q;
		case CursorEffect::SonarRipples: return u"Sonar Ripples"_q;
		case CursorEffect::CometTrail: return u"Comet Trail"_q;
		case CursorEffect::MagneticMatrix: return u"Magnetic Matrix"_q;
		}
		return u"Antigravity Halo"_q;
	};
	const auto effectLabel = box->lifetime().make_state<rpl::variable<QString>>(
		u"Effect: "_q + cursorEffectName(state->cursorEffect) + u"  ▾"_q);
	const auto effectMenu = box->lifetime().make_state<base::unique_qptr<Ui::PopupMenu>>();
	const auto effectButton = ::Settings::AddButtonWithIcon(
		container,
		effectLabel->value(),
		st::settingsButtonNoIcon);
	effectButton->setClickedCallback([=] {
		*effectMenu = base::make_unique_q<Ui::PopupMenu>(
			box.get(),
			st::popupMenuWithIcons);
		const std::array<CursorEffect, 7> options = {
			CursorEffect::None,
			CursorEffect::AntigravityHalo,
			CursorEffect::ConstellationWeb,
			CursorEffect::OrbitalVortex,
			CursorEffect::SonarRipples,
			CursorEffect::CometTrail,
			CursorEffect::MagneticMatrix,
		};
		for (const auto opt : options) {
			const auto title = (opt == state->cursorEffect)
				? (u"✓ "_q + cursorEffectName(opt))
				: cursorEffectName(opt);
			(*effectMenu)->addAction(title, [=] {
				state->cursorEffect = opt;
				*effectLabel = u"Effect: "_q + cursorEffectName(opt) + u"  ▾"_q;
				save();
			});
		}
		(*effectMenu)->popup(QCursor::pos());
	});

	AddIntSlider(
		container,
		u"Effect particle density"_q,
		15,
		100,
		5,
		state->cursorFieldDensity,
		formatPercent,
		[=](int v) { state->cursorFieldDensity = v; save(); });

	AddIntSlider(
		container,
		u"Effect particle size"_q,
		40,
		200,
		5,
		state->cursorFieldSize,
		formatPercent,
		[=](int v) { state->cursorFieldSize = v; save(); });

	AddIntSlider(
		container,
		u"Cursor follow speed"_q,
		10,
		100,
		5,
		state->cursorFollowSpeed,
		formatPercent,
		[=](int v) { state->cursorFollowSpeed = v; save(); });

	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddDivider(container);
	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddSubsectionTitle(container, rpl::single(u"Telegram Audio Visualizer"_q));

	addToggle(u"Enable audio visualizer"_q, state->audioEnabled, [=](bool v) {
		state->audioEnabled = v;
	});

	const auto styleGroup = std::make_shared<Ui::RadiobuttonGroup>(
		int(state->audioStyle));
	const auto addStyleOption = [&](const QString &label, AudioStyle value) {
		container->add(
			object_ptr<Ui::Radiobutton>(
				container,
				styleGroup,
				int(value),
				label,
				st::settingsSendType),
			st::settingsSendTypePadding);
	};
	addStyleOption(u"Symmetric center bars (mirror)"_q, AudioStyle::Mirror);
	addStyleOption(u"Classic bars"_q, AudioStyle::Bars);
	addStyleOption(u"Smooth wave"_q, AudioStyle::Wave);
	styleGroup->setChangedCallback([=](int value) {
		state->audioStyle = static_cast<AudioStyle>(value);
		save();
	});

	Ui::AddSkip(container, st::settingsCheckboxesSkip);

	const auto formatPx = [](int v) { return QString::number(v) + u" px"_q; };

	AddIntSlider(
		container,
		u"Audio sensitivity"_q,
		20,
		250,
		10,
		state->audioSensitivity,
		formatPercent,
		[=](int v) { state->audioSensitivity = v; save(); });

	AddIntSlider(
		container,
		u"Visualizer bar width"_q,
		1,
		6,
		1,
		state->audioBarWidth,
		formatPx,
		[=](int v) { state->audioBarWidth = v; save(); });

	AddIntSlider(
		container,
		u"Visualizer bar spacing"_q,
		1,
		8,
		1,
		state->audioBarGap,
		formatPx,
		[=](int v) { state->audioBarGap = v; save(); });

	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddDivider(container);
	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddSubsectionTitle(container, rpl::single(u"Custom Colors (Light & Dark)"_q));

	const auto addColorPickerRow = [&](
			const QString &label,
			const QColor &defaultDark,
			const QColor &defaultLight,
			Fn<QString()> getter,
			Fn<void(QString)> setter) {
		const auto button = ::Settings::AddButtonWithIcon(
			container,
			rpl::single(label),
			st::settingsButtonNoIcon);
		const auto swatch = Ui::CreateChild<Ui::RpWidget>(button.get());
		swatch->resize(24, 24);
		swatch->setAttribute(Qt::WA_TransparentForMouseEvents);
		button->sizeValue(
		) | rpl::on_next([=](QSize size) {
			swatch->move(
				size.width() - swatch->width() - st::settingsButtonNoIcon.padding.right(),
				(size.height() - swatch->height()) / 2);
		}, swatch->lifetime());
		swatch->paintRequest(
		) | rpl::on_next([=] {
			QPainter p(swatch);
			p.setRenderHint(QPainter::Antialiasing, true);
			const auto hex = getter();
			const auto fallback = Window::Theme::IsNightMode()
				? defaultDark
				: defaultLight;
			const auto col = (!hex.isEmpty() && QColor(hex).isValid())
				? QColor(hex)
				: fallback;
			p.setBrush(col);
			p.setPen(QPen(st::windowSubTextFg->c, 1.2));
			p.drawEllipse(QRectF(2.0, 2.0, 20.0, 20.0));
		}, swatch->lifetime());

		swatchRows->push_back({ [=] { swatch->update(); } });

		button->setClickedCallback([=] {
			const auto hex = getter();
			const auto fallback = Window::Theme::IsNightMode()
				? defaultDark
				: defaultLight;
			const auto initial = (!hex.isEmpty() && QColor(hex).isValid())
				? QColor(hex)
				: fallback;
			box->uiShow()->showBox(Box([=](not_null<Ui::GenericBox*> pickerBox) {
				pickerBox->setTitle(rpl::single(label));
				const auto editor = pickerBox->addRow(
					object_ptr<ColorEditor>(
						pickerBox,
						ColorEditor::Mode::HSL,
						initial));
				const auto apply = [=] {
					setter(editor->color().name(QColor::HexRgb).toUpper());
					save();
					swatch->update();
					pickerBox->closeBox();
				};
				editor->submitRequests(
				) | rpl::on_next(apply, pickerBox->lifetime());
				pickerBox->addButton(rpl::single(u"Apply"_q), apply);
				pickerBox->addButton(rpl::single(u"Cancel"_q), [=] {
					pickerBox->closeBox();
				});
				pickerBox->addLeftButton(rpl::single(u"Auto"_q), [=] {
					setter(QString());
					save();
					swatch->update();
					pickerBox->closeBox();
				});
			}));
		});
	};

	addColorPickerRow(
		u"Glow color"_q,
		QColor(230, 240, 255),
		QColor(72, 138, 255),
		[=] { return state->glowColor; },
		[=](QString v) { state->glowColor = std::move(v); });
	addColorPickerRow(
		u"Spec & particles color"_q,
		QColor(255, 255, 255),
		QColor(80, 125, 210),
		[=] { return state->specColor; },
		[=](QString v) { state->specColor = std::move(v); });
	addColorPickerRow(
		u"Cursor effect color"_q,
		QColor(255, 255, 255),
		QColor(59, 130, 246),
		[=] { return state->cursorFieldColor; },
		[=](QString v) { state->cursorFieldColor = std::move(v); });
	addColorPickerRow(
		u"Visualizer color"_q,
		QColor(255, 255, 255),
		QColor(37, 99, 235),
		[=] { return state->visualizerColor; },
		[=](QString v) { state->visualizerColor = std::move(v); });
	addColorPickerRow(
		u"Text color"_q,
		QColor(240, 243, 248),
		QColor(24, 28, 36),
		[=] { return state->customTextColor; },
		[=](QString v) { state->customTextColor = std::move(v); });
	addColorPickerRow(
		u"Notification badge color"_q,
		QColor(230, 235, 245),
		QColor(59, 130, 246),
		[=] { return state->customBadgeColor; },
		[=](QString v) { state->customBadgeColor = std::move(v); });

	::Settings::AddButtonWithIcon(
		container,
		rpl::single(u"Reset Custom Colors to Auto"_q),
		st::settingsButtonNoIcon)->setClickedCallback([=] {
		state->glowColor.clear();
		state->specColor.clear();
		state->cursorFieldColor.clear();
		state->visualizerColor.clear();
		state->customTextColor.clear();
		state->customBadgeColor.clear();
		save();
		for (const auto &row : *swatchRows) {
			row.refresh();
		}
		if (Window::Theme::IsNightMode()) {
			ApplyTheme(window);
		} else {
			ApplyLightTheme(window);
		}
	});

	const auto ru = IsRussianUiLanguage();

	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddDivider(container);
	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddSubsectionTitle(container, rpl::single(ru
		? QString::fromUtf8("Приватность (Призрак)")
		: u"Privacy (Ghost)"_q));

	addToggle(
		ru ? QString::fromUtf8("Просмотр удалённых сообщений") : u"Keep deleted messages (Anti-Delete)"_q,
		state->keepDeletedMessages,
		[=](bool v) { state->keepDeletedMessages = v; });
	addToggle(
		ru ? QString::fromUtf8("История редактирования сообщений") : u"Save message edit history"_q,
		state->saveEditHistory,
		[=](bool v) { state->saveEditHistory = v; });
	addToggle(
		ru ? QString::fromUtf8("Сохранять исчезающие фото/видео") : u"Save disappearing photos & videos"_q,
		state->saveDisappearingMedia,
		[=](bool v) { state->saveDisappearingMedia = v; });
	addToggle(
		ru ? QString::fromUtf8("Скрытие статуса «печатает»") : u"Hide \"typing...\" status"_q,
		state->hideTypingStatus,
		[=](bool v) { state->hideTypingStatus = v; });
	addToggle(
		ru ? QString::fromUtf8("Чтение без галочек") : u"Ghost read messages"_q,
		state->ghostReadMessages,
		[=](bool v) { state->ghostReadMessages = v; });
	addToggle(
		ru ? QString::fromUtf8("Анонимный просмотр историй") : u"Anonymous story viewing"_q,
		state->ghostReadStories,
		[=](bool v) { state->ghostReadStories = v; });

	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddDivider(container);
	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddSubsectionTitle(container, rpl::single(ru
		? QString::fromUtf8("Обход блокировок (Без VPN)")
		: u"DPI Bypass (No VPN)"_q));

	addToggle(
		ru ? QString::fromUtf8("Встроенный обход DPI") : u"Built-in DPI bypass"_q,
		state->enableDpiBypass,
		[=](bool v) {
			state->enableDpiBypass = v;
			SaveSettings(*state);
			if (v) {
				DpiProxyManager::Instance().start();
			} else {
				DpiProxyManager::Instance().stop();
			}
		});

	const auto formatPresetLabel = [=](int preset) {
		const auto prefix = ru
			? QString::fromUtf8("Стратегия обхода: ")
			: u"Bypass strategy: "_q;
		return prefix + DpiProxyManager::PresetTitle(preset, ru) + u"  ▾"_q;
	};
	const auto presetLabel = box->lifetime().make_state<rpl::variable<QString>>(
		formatPresetLabel(state->dpiBypassPreset));
	const auto presetMenu = box->lifetime().make_state<base::unique_qptr<Ui::PopupMenu>>();
	const auto presetButton = ::Settings::AddButtonWithIcon(
		container,
		presetLabel->value(),
		st::settingsButtonNoIcon);

	const auto formatCustomArgsLabel = [=](const QString &args) {
		const auto prefix = ru
			? QString::fromUtf8("Свои параметры ciadpi: ")
			: u"Custom ciadpi args: "_q;
		const auto effective = args.trimmed().isEmpty()
			? QString::fromLatin1(kDefaultDpiBypassArgs)
			: args.trimmed();
		const auto shown = (effective.size() > 36)
			? (effective.left(33) + u"..."_q)
			: effective;
		return prefix + shown;
	};
	const auto customArgsLabel = box->lifetime().make_state<rpl::variable<QString>>(
		formatCustomArgsLabel(state->dpiBypassCustomArgs));
	const auto customArgsWrap = container->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			container,
			object_ptr<Ui::VerticalLayout>(container)));
	const auto customArgsButton = ::Settings::AddButtonWithIcon(
		customArgsWrap->entity(),
		customArgsLabel->value(),
		st::settingsButtonNoIcon);
	customArgsWrap->toggle(
		state->dpiBypassPreset == 4,
		anim::type::instant);

	presetButton->setClickedCallback([=] {
		*presetMenu = base::make_unique_q<Ui::PopupMenu>(
			box.get(),
			st::popupMenuWithIcons);
		const auto titles = DpiProxyManager::PresetTitles(ru);
		for (auto i = 0; i < int(titles.size()); ++i) {
			const auto title = (i == state->dpiBypassPreset)
				? (u"✓ "_q + titles[i])
				: titles[i];
			(*presetMenu)->addAction(title, [=] {
				state->dpiBypassPreset = i;
				*presetLabel = formatPresetLabel(i);
				customArgsWrap->toggle(i == 4, anim::type::normal);
				save();
				if (state->enableDpiBypass) {
					DpiProxyManager::Instance().restart();
				}
			});
		}
		(*presetMenu)->popup(QCursor::pos());
	});

	customArgsButton->setClickedCallback([=] {
		box->uiShow()->showBox(Box([=](not_null<Ui::GenericBox*> argsBox) {
			argsBox->setTitle(rpl::single(ru
				? QString::fromUtf8("Свои параметры ciadpi")
				: u"Custom ciadpi arguments"_q));
			const auto field = argsBox->addRow(object_ptr<Ui::InputField>(
				argsBox,
				st::defaultInputField,
				Ui::InputField::Mode::NoNewlines,
				rpl::single(QString::fromLatin1(kDefaultDpiBypassArgs)),
				state->dpiBypassCustomArgs));
			const auto apply = [=] {
				const auto trimmed = field->getLastText().trimmed();
				state->dpiBypassCustomArgs = trimmed.isEmpty()
					? QString::fromLatin1(kDefaultDpiBypassArgs)
					: trimmed;
				*customArgsLabel = formatCustomArgsLabel(state->dpiBypassCustomArgs);
				save();
				if (state->enableDpiBypass && state->dpiBypassPreset == 4) {
					DpiProxyManager::Instance().restart();
				}
				argsBox->closeBox();
			};
			field->submits(
			) | rpl::on_next([=] { apply(); }, argsBox->lifetime());
			argsBox->addButton(
				rpl::single(ru ? QString::fromUtf8("Сохранить") : u"Save"_q),
				apply);
			argsBox->addButton(
				rpl::single(ru ? QString::fromUtf8("Отмена") : u"Cancel"_q),
				[=] { argsBox->closeBox(); });
			argsBox->addLeftButton(
				rpl::single(ru ? QString::fromUtf8("По умолчанию") : u"Default"_q),
				[=] {
					field->setText(QString::fromLatin1(kDefaultDpiBypassArgs));
				});
		}));
	});

	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddDivider(container);
	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddSubsectionTitle(container, rpl::single(ru
		? QString::fromUtf8("Чаты и интерфейс")
		: u"Chats & Interface"_q));

	addToggle(
		ru ? QString::fromUtf8("Снятие запрета на копирование и пересылку") : u"Bypass copy & forward restrictions"_q,
		state->bypassNoForwards,
		[=](bool v) { state->bypassNoForwards = v; });
	addToggle(
		ru ? QString::fromUtf8("Подтверждение перед звонком") : u"Confirm before calling"_q,
		state->confirmCalls,
		[=](bool v) { state->confirmCalls = v; });
	addToggle(
		ru ? QString::fromUtf8("Показывать ID и DC в профиле") : u"Show User / Chat ID & DC in profile"_q,
		state->showPeerIds,
		[=](bool v) { state->showPeerIds = v; });
	addToggle(
		ru ? QString::fromUtf8("Показывать секунды во времени (ЧЧ:ММ:СС)") : u"Show seconds in message time (HH:MM:SS)"_q,
		state->showSecondsInTime,
		[=](bool v) { state->showSecondsInTime = v; });
	addToggle(
		ru ? QString::fromUtf8("Скрыть панель историй в списке чатов") : u"Hide Stories bar in chat list"_q,
		state->hideStories,
		[=](bool v) { state->hideStories = v; });

	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddDivider(container);
	Ui::AddSkip(container, st::settingsCheckboxesSkip);
	Ui::AddSubsectionTitle(container, rpl::single(u"Presets (JSON)"_q));

	::Settings::AddButtonWithIcon(
		container,
		rpl::single(u"Export .senta Preset (.json)"_q),
		st::settingsButtonNoIcon)->setClickedCallback([=] {
		const auto path = QFileDialog::getSaveFileName(
			box.get(),
			u"Export .senta Preset"_q,
			u"aether-senta-preset.json"_q,
			u"JSON Files (*.json)"_q);
		if (path.isEmpty()) {
			return;
		}
		QFile f(path);
		if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
			f.write(ExportSettingsJson());
			f.close();
			box->uiShow()->showToast(u"Preset exported!"_q);
		}
	});

	::Settings::AddButtonWithIcon(
		container,
		rpl::single(u"Import .senta Preset (.json)"_q),
		st::settingsButtonNoIcon)->setClickedCallback([=] {
		const auto path = QFileDialog::getOpenFileName(
			box.get(),
			u"Import .senta Preset"_q,
			QString(),
			u"JSON Files (*.json)"_q);
		if (path.isEmpty()) {
			return;
		}
		QFile f(path);
		if (f.open(QIODevice::ReadOnly) && ImportSettingsJson(f.readAll())) {
			DpiProxyManager::Instance().restart();
			box->uiShow()->showToast(u"Preset imported!"_q);
			box->closeBox();
		} else {
			box->uiShow()->showToast(u"Invalid preset file"_q);
		}
	});

	Ui::AddSkip(container, st::settingsCheckboxesSkip);

	box->addLeftButton(rpl::single(u"Reset"_q), [=] {
		SaveSettings(Settings{});
		DpiProxyManager::Instance().restart();
		box->closeBox();
	});
	box->addButton(tr::lng_close(), [=] {
		box->closeBox();
	});
}

} // namespace Senta
