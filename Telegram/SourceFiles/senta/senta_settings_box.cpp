/*
This file is part of Herogram, a Telegram Desktop fork.
*/
#include "senta/senta_settings_box.h"

#include "lang/lang_keys.h"
#include "senta/senta_settings.h"
#include "settings/settings_common.h"
#include "ui/layers/generic_box.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/continuous_sliders.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_controller.h"

#include "styles/style_layers.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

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

} // namespace

void BuildSettingsBox(
		not_null<Ui::GenericBox*> box,
		Window::Controller *window) {
	box->setTitle(rpl::single(u".senta Visuals"_q));

	const auto state = box->lifetime().make_state<Settings>(CurrentSettings());
	const auto save = [=] {
		SaveSettings(*state);
	};

	const auto container = box->verticalLayout();

	::Settings::AddButtonWithIcon(
		container,
		rpl::single(u"Apply .senta Black Theme"_q),
		st::settingsButtonNoIcon)->setClickedCallback([=] {
		ApplyTheme(window);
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

	AddIntSlider(
		container,
		u"Audio sensitivity"_q,
		20,
		250,
		10,
		state->audioSensitivity,
		formatPercent,
		[=](int v) { state->audioSensitivity = v; save(); });

	Ui::AddSkip(container, st::settingsCheckboxesSkip);

	box->addLeftButton(rpl::single(u"Reset"_q), [=] {
		SaveSettings(Settings{});
		box->closeBox();
	});
	box->addButton(tr::lng_close(), [=] {
		box->closeBox();
	});
}

} // namespace Senta
