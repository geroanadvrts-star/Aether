/*
This file is part of Herogram, a Telegram Desktop fork.
*/
#include "senta/senta_scene.h"

#include "senta/senta_audio_analyzer.h"
#include "senta/senta_settings.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QTimer>
#include <QtGui/QCursor>
#include <QtGui/QFontDatabase>
#include <QtGui/QFontMetricsF>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QRadialGradient>
#include <QtWidgets/QWidget>

#include <array>
#include <cmath>
#include <random>
#include <vector>

namespace Senta {
namespace {

constexpr auto kFrameIntervalMs = 25; // ~40 FPS
constexpr auto kMaxDtSeconds = 0.05;
constexpr auto kInteractRadius = 115.0;
constexpr auto kTwoPi = 2.0 * 3.14159265358979323846;

struct AmbientGlow {
	double baseX = 0.;
	double baseY = 0.;
	double ampX = 0.;
	double ampY = 0.;
	double speedX = 0.;
	double speedY = 0.;
	double phase = 0.;
	double radiusFrac = 0.34;
	double pulseSpeed = 0.3;
	QColor tint;
	double weight = 1.;
};

const std::array<AmbientGlow, 4> kAmbientGlows = {{
	{ 0.20, 0.28, 0.11, 0.08, 0.16, 0.12, 0.0, 0.34, 0.32, QColor(235, 242, 255), 1.00 },
	{ 0.52, 0.22, 0.13, 0.08, 0.11, 0.15, 1.9, 0.38, 0.26, QColor(255, 255, 255), 0.88 },
	{ 0.28, 0.76, 0.12, 0.09, 0.14, 0.10, 3.5, 0.35, 0.28, QColor(225, 235, 255), 0.92 },
	{ 0.82, 0.26, 0.09, 0.11, 0.12, 0.16, 5.1, 0.30, 0.35, QColor(255, 255, 255), 0.82 },
}};

struct Particle {
	double x = 0.;
	double y = 0.;
	double vx = 0.;
	double vy = 0.;
	double radius = 1.;
	double baseAlpha = 0.6;
	double twinklePhase = 0.;
	double twinkleSpeed = 1.;
	double swayPhase = 0.;
	double swayAmp = 5.;
};

double RandomUnit() {
	static thread_local std::mt19937 rng(std::random_device{}());
	static thread_local std::uniform_real_distribution<double> dist(0.0, 1.0);
	return dist(rng);
}

QFont ResolveLogoFont(int pixelSize) {
	static const QString resolvedFamily = []() -> QString {
		const auto families = QFontDatabase::families();
		for (const auto &candidate : {
				u"Century Gothic"_q,
				u"Bahnschrift"_q,
				u"Segoe UI"_q }) {
			if (families.contains(candidate, Qt::CaseInsensitive)) {
				return candidate;
			}
		}
		return u"Segoe UI"_q;
	}();
	QFont font(resolvedFamily);
	font.setPixelSize(pixelSize);
	font.setWeight(QFont::Normal);
	font.setLetterSpacing(QFont::PercentageSpacing, 112.0);
	return font;
}

class SceneState final {
public:
	enum class Kind {
		Chat,
		Dialogs,
		Player,
	};

	explicit SceneState(Kind kind) : _kind(kind) {
		_smoothSpectrum.fill(0.f);
	}

	Kind kind() const {
		return _kind;
	}

	void ensureSize(int w, int h, int targetCount) {
		if (w <= 0 || h <= 0) {
			return;
		}
		if (_width <= 0 || _height <= 0) {
			_width = w;
			_height = h;
		} else if (_width != w || _height != h) {
			const auto sx = double(w) / double(_width);
			const auto sy = double(h) / double(_height);
			for (auto &p : _particles) {
				p.x *= sx;
				p.y *= sy;
			}
			_width = w;
			_height = h;
		}
		syncParticleCount(targetCount);
	}

	void advance(
			double dt,
			double tSec,
			const Settings &settings,
			std::optional<QPointF> cursorLocal) {
		if (_kind == Kind::Player) {
			advanceAudio(dt, settings);
			return;
		}
		if (_width <= 0 || _height <= 0) {
			return;
		}
		const auto targetCount = (_kind == Kind::Dialogs)
			? std::max(10, settings.particleCount / 3)
			: settings.particleCount;
		syncParticleCount(targetCount);

		const auto spd = settings.particleSpeed / 50.0;
		for (auto i = 0; i < int(_particles.size()); ++i) {
			auto &p = _particles[i];
			p.twinklePhase += p.twinkleSpeed * dt;
			const auto sway = std::sin(tSec * 0.7 + p.swayPhase) * p.swayAmp;

			p.x += (p.vx + sway) * dt * spd;
			p.y += p.vy * dt * spd;

			if (settings.mouseInteract && cursorLocal.has_value()) {
				const auto dx = p.x - cursorLocal->x();
				const auto dy = p.y - cursorLocal->y();
				const auto distSq = dx * dx + dy * dy;
				if (distSq < kInteractRadius * kInteractRadius && distSq > 0.01) {
					const auto dist = std::sqrt(distSq);
					const auto force = (1.0 - dist / kInteractRadius) * 65.0 * dt;
					p.x += (dx / dist) * force;
					p.y += (dy / dist) * force;
				}
			}

			if (p.y < -p.radius * 6.0) {
				_particles[i] = createParticle(false);
				continue;
			}
			if (p.x < -20.0) {
				p.x = _width + 20.0;
			} else if (p.x > _width + 20.0) {
				p.x = -20.0;
			}
		}

		if (_kind == Kind::Chat) {
			advanceAudio(dt, settings);
		}
	}

	void advanceAudio(double dt, const Settings &settings) {
		if (!settings.audioEnabled) {
			_smoothSpectrum.fill(0.f);
			_audioActive = false;
			return;
		}
		std::array<float, kAudioBarCount> target{};
		auto active = false;
		AudioAnalyzer::Instance().sampleSpectrum(
			settings.audioSensitivity / 100.f,
			target,
			active);
		_audioActive = active;

		const auto attack = float(1.0 - std::exp(-32.0 * dt));
		const auto decay = float(1.0 - std::exp(-10.0 * dt));
		auto maxLevel = 0.f;
		for (auto i = 0; i < kAudioBarCount; ++i) {
			const auto t = active ? target[i] : 0.f;
			const auto s = _smoothSpectrum[i];
			const auto k = (t > s) ? attack : decay;
			_smoothSpectrum[i] = s + (t - s) * k;
			maxLevel = std::max(maxLevel, _smoothSpectrum[i]);
		}
		_audioSettled = !active && (maxLevel < 0.005f);
	}

	void paintGlows(QPainter &p, double tSec, const Settings &settings) const {
		const auto strength = settings.bgGlowIntensity / 100.0;
		if (strength <= 0.005 || _width <= 0 || _height <= 0) {
			return;
		}
		const auto minDim = double(std::min(_width, _height));
		for (const auto &orb : kAmbientGlows) {
			const auto gx = (orb.baseX + std::sin(tSec * orb.speedX + orb.phase) * orb.ampX) * _width;
			const auto gy = (orb.baseY + std::cos(tSec * orb.speedY + orb.phase * 1.3) * orb.ampY) * _height;
			const auto pulse = 0.72 + 0.28 * std::sin(tSec * orb.pulseSpeed + orb.phase);
			const auto r = orb.radiusFrac * minDim * (0.92 + 0.12 * pulse);
			const auto alpha = 0.18 * strength * orb.weight * pulse;

			QRadialGradient grad(QPointF(gx, gy), r);
			auto c0 = orb.tint;
			c0.setAlphaF(std::clamp(alpha, 0.0, 1.0));
			auto c1 = orb.tint;
			c1.setAlphaF(std::clamp(alpha * 0.55, 0.0, 1.0));
			auto c2 = orb.tint;
			c2.setAlphaF(std::clamp(alpha * 0.18, 0.0, 1.0));
			auto c3 = orb.tint;
			c3.setAlphaF(0.0);

			grad.setColorAt(0.0, c0);
			grad.setColorAt(0.35, c1);
			grad.setColorAt(0.70, c2);
			grad.setColorAt(1.0, c3);

			p.setPen(Qt::NoPen);
			p.setBrush(grad);
			p.drawEllipse(QPointF(gx, gy), r, r);
		}
	}

	void paintParticles(
			QPainter &p,
			const Settings &settings,
			double alphaScale = 1.0,
			double yOffset = 0.0) const {
		const auto szScale = settings.particleSize / 100.0;
		p.setPen(Qt::NoPen);
		for (const auto &pt : _particles) {
			const auto twinkle = 0.78 + 0.22 * std::sin(pt.twinklePhase);
			const auto alpha = std::clamp(pt.baseAlpha * twinkle, 0.25, 1.0) * alphaScale;
			const auto r = std::max(0.6, pt.radius * szScale);
			p.setBrush(QColor(255, 255, 255, int(std::lround(alpha * 255.0))));
			p.drawEllipse(QPointF(pt.x, pt.y + yOffset), r, r);
		}
	}

	void paintVisualizer(
			QPainter &p,
			const QRectF &rect,
			const Settings &settings,
			double baseAlphaScale = 1.0) const {
		if (!settings.audioEnabled || rect.width() <= 4.0 || rect.height() <= 4.0) {
			return;
		}
		const auto aw = rect.width();
		const auto ah = rect.height();

		if (settings.audioStyle == AudioStyle::Wave) {
			const auto cy = rect.top() + ah * 0.5;
			QPainterPath path;
			for (auto i = 0; i < kAudioBarCount; ++i) {
				const auto normX = double(i) / double(kAudioBarCount - 1);
				const auto x = rect.left() + normX * aw;
				const auto amp = std::min(1.0, double(_smoothSpectrum[i]));
				const auto dir = (i % 2 == 0) ? -1.0 : 1.0;
				const auto y = cy + dir * amp * (ah * 0.44);
				if (i == 0) {
					path.moveTo(x, y);
				} else {
					const auto prevX = rect.left() + (double(i - 1) / double(kAudioBarCount - 1)) * aw;
					const auto prevAmp = std::min(1.0, double(_smoothSpectrum[i - 1]));
					const auto prevDir = ((i - 1) % 2 == 0) ? -1.0 : 1.0;
					const auto prevY = cy + prevDir * prevAmp * (ah * 0.44);
					const auto mx = (prevX + x) * 0.5;
					path.cubicTo(mx, prevY, mx, y, x, y);
				}
			}
			QPen pen(QColor(255, 255, 255, int(std::lround(224.0 * baseAlphaScale))), 1.6);
			pen.setCapStyle(Qt::RoundCap);
			p.setPen(pen);
			p.setBrush(Qt::NoBrush);
			p.drawPath(path);
			return;
		}

		const auto step = aw / double(kAudioBarCount);
		const auto barW = std::max(2.0, step * 0.46);
		p.setPen(Qt::NoPen);

		for (auto i = 0; i < kAudioBarCount; ++i) {
			float val = 0.f;
			if (settings.audioStyle == AudioStyle::Mirror) {
				const auto centerIdx = (kAudioBarCount - 1) * 0.5;
				const auto distFromCenter = std::abs(double(i) - centerIdx) / centerIdx;
				const auto freqIdx = std::min(
					kAudioBarCount - 1,
					int(std::floor(distFromCenter * (kAudioBarCount - 1))));
				val = _smoothSpectrum[freqIdx];
			} else {
				val = _smoothSpectrum[i];
			}

			const auto clamped = std::clamp(double(val), 0.0, 1.0);
			const auto x = rect.left() + i * step + (step - barW) * 0.5;
			const auto barH = std::max(2.2, clamped * (ah - 4.0));
			const auto y = (settings.audioStyle == AudioStyle::Mirror)
				? (rect.top() + (ah - barH) * 0.5)
				: (rect.top() + ah - barH - 2.0);
			const auto alpha = (0.24 + clamped * 0.72) * baseAlphaScale;
			p.setBrush(QColor(255, 255, 255, int(std::lround(std::clamp(alpha, 0.0, 1.0) * 255.0))));
			const auto rad = barW * 0.5;
			p.drawRoundedRect(QRectF(x, y, barW, barH), rad, rad);
		}
	}

	bool shouldAnimatePlayer(const Settings &settings) const {
		return settings.enabled && settings.audioEnabled && (_audioActive || !_audioSettled);
	}

private:
	Particle createParticle(bool randomY) const {
		const auto roll = RandomUnit();
		double radius = 1.0;
		double baseAlpha = 0.6;
		double speedY = -14.0;
		if (roll < 0.50) {
			radius = 0.8 + RandomUnit() * 0.55;
			baseAlpha = 0.45 + RandomUnit() * 0.35;
			speedY = -(10.0 + RandomUnit() * 14.0);
		} else if (roll < 0.88) {
			radius = 1.35 + RandomUnit() * 0.75;
			baseAlpha = 0.65 + RandomUnit() * 0.30;
			speedY = -(16.0 + RandomUnit() * 20.0);
		} else {
			radius = 2.1 + RandomUnit() * 0.85;
			baseAlpha = 0.78 + RandomUnit() * 0.22;
			speedY = -(22.0 + RandomUnit() * 22.0);
		}
		return Particle{
			.x = RandomUnit() * std::max(1, _width),
			.y = randomY
				? (RandomUnit() * std::max(1, _height))
				: (_height + radius * 4.0 + RandomUnit() * 40.0),
			.vx = (RandomUnit() - 0.5) * 9.0,
			.vy = speedY,
			.radius = radius,
			.baseAlpha = baseAlpha,
			.twinklePhase = RandomUnit() * kTwoPi,
			.twinkleSpeed = 0.7 + RandomUnit() * 1.5,
			.swayPhase = RandomUnit() * kTwoPi,
			.swayAmp = 3.0 + RandomUnit() * 8.0,
		};
	}

	void syncParticleCount(int target) {
		target = std::clamp(target, 0, 450);
		while (int(_particles.size()) < target) {
			_particles.push_back(createParticle(true));
		}
		if (int(_particles.size()) > target) {
			_particles.resize(target);
		}
	}

	Kind _kind = Kind::Chat;
	int _width = 0;
	int _height = 0;
	std::vector<Particle> _particles;
	std::array<float, kAudioBarCount> _smoothSpectrum{};
	bool _audioActive = false;
	bool _audioSettled = true;

};

class HostManager final {
public:
	static HostManager &Instance() {
		static HostManager instance;
		return instance;
	}

	SceneState &stateFor(not_null<QWidget*> widget, SceneState::Kind kind) {
		const auto raw = widget.get();
		for (auto &entry : _entries) {
			if (entry.widget == raw) {
				return *entry.state;
			}
		}
		auto state = std::make_unique<SceneState>(kind);
		auto *statePtr = state.get();
		_entries.push_back({ raw, std::move(state) });

		QObject::connect(raw, &QObject::destroyed, raw, [this, raw] {
			remove(raw);
		});
		ensureTimer();
		return *statePtr;
	}

	double elapsedSeconds() const {
		return _clock.elapsed() / 1000.0;
	}

private:
	struct Entry {
		QWidget *widget = nullptr;
		std::unique_ptr<SceneState> state;
	};

	HostManager() {
		_clock.start();
		_lastMs = 0;
	}

	void remove(QWidget *raw) {
		std::erase_if(_entries, [raw](const Entry &e) {
			return e.widget == raw;
		});
		if (_entries.empty()) {
			_timer.stop();
		}
	}

	void ensureTimer() {
		if (!_timerConnected) {
			_timerConnected = true;
			_timer.setInterval(kFrameIntervalMs);
			QObject::connect(&_timer, &QTimer::timeout, [this] {
				tick();
			});
		}
		if (!_timer.isActive()) {
			_timer.start();
		}
	}

	void tick() {
		const auto nowMs = _clock.elapsed();
		const auto dt = std::min(
			std::max(0.001, (nowMs - _lastMs) / 1000.0),
			kMaxDtSeconds);
		_lastMs = nowMs;
		const auto tSec = nowMs / 1000.0;
		const auto settings = CurrentSettings();
		const auto globalCursor = QCursor::pos();

		for (auto &entry : _entries) {
			auto *w = entry.widget;
			if (!w || !w->isVisible()) {
				continue;
			}
			const auto *win = w->window();
			if (win && win->isMinimized()) {
				continue;
			}
			if (entry.state->kind() == SceneState::Kind::Player) {
				entry.state->advance(dt, tSec, settings, std::nullopt);
				if (entry.state->shouldAnimatePlayer(settings)) {
					w->update();
				}
				continue;
			}
			if (!settings.enabled) {
				continue;
			}
			if (entry.state->kind() == SceneState::Kind::Chat && !settings.showParticlesInChat) {
				continue;
			}
			if (entry.state->kind() == SceneState::Kind::Dialogs && !settings.showParticlesInDialogs) {
				continue;
			}

			std::optional<QPointF> cursorLocal;
			if (settings.mouseInteract && win && win->isActiveWindow()) {
				const auto local = w->mapFromGlobal(globalCursor);
				if (w->rect().contains(local)) {
					cursorLocal = QPointF(local);
				}
			}
			entry.state->advance(dt, tSec, settings, cursorLocal);
			w->update();
		}
	}

	std::vector<Entry> _entries;
	QTimer _timer;
	bool _timerConnected = false;
	QElapsedTimer _clock;
	qint64 _lastMs = 0;

};

} // namespace

void PaintChatBackground(
		not_null<QWidget*> widget,
		QPainter &p,
		QSize fillSize,
		QRect clip) {
	const auto settings = CurrentSettings();
	if (!settings.enabled || !settings.showParticlesInChat) {
		return;
	}
	auto &mgr = HostManager::Instance();
	auto &state = mgr.stateFor(widget, SceneState::Kind::Chat);
	state.ensureSize(fillSize.width(), fillSize.height(), settings.particleCount);

	p.save();
	p.setRenderHint(QPainter::Antialiasing, true);
	p.fillRect(clip, QColor(0, 0, 0));
	state.paintGlows(p, mgr.elapsedSeconds(), settings);
	state.paintParticles(p, settings);
	p.restore();
}

void PaintEmptyChatOverlay(
		not_null<QWidget*> widget,
		QPainter &p,
		QRect area) {
	const auto settings = CurrentSettings();
	if (!settings.enabled || !settings.logoEnabled) {
		return;
	}
	auto &mgr = HostManager::Instance();
	auto &state = mgr.stateFor(widget, SceneState::Kind::Chat);
	const auto tSec = mgr.elapsedSeconds();

	p.save();
	p.setRenderHint(QPainter::Antialiasing, true);
	p.setRenderHint(QPainter::TextAntialiasing, true);

	const auto cx = area.center().x();
	const auto cy = area.center().y();
	const auto g = settings.logoGlowIntensity / 100.0;

	// Soft breathing elliptical glow behind .senta (6s cycle from index.html).
	if (g > 0.005) {
		const auto breath = 0.5 - 0.5 * std::cos(tSec * (kTwoPi / 6.0));
		const auto scale = 0.96 + 0.10 * breath;
		const auto opacity = 0.65 + 0.25 * breath;

		const auto rx = 180.0 * scale;
		const auto ry = 92.0 * scale;
		p.save();
		p.translate(cx, cy);
		p.scale(1.0, ry / rx);
		QRadialGradient glow(QPointF(0, 0), rx);
		glow.setColorAt(0.0, QColor(255, 255, 255, int(std::lround(255.0 * 0.22 * g * opacity))));
		glow.setColorAt(0.35, QColor(225, 235, 255, int(std::lround(255.0 * 0.10 * g * opacity))));
		glow.setColorAt(0.65, QColor(255, 255, 255, int(std::lround(255.0 * 0.025 * g * opacity))));
		glow.setColorAt(1.0, QColor(0, 0, 0, 0));
		p.setPen(Qt::NoPen);
		p.setBrush(glow);
		p.drawEllipse(QPointF(0, 0), rx, rx);
		p.restore();
	}

	const auto font = ResolveLogoFont(46);
	p.setFont(font);
	const auto fm = QFontMetricsF(font);
	const auto text = settings.logoText;
	const auto textW = fm.horizontalAdvance(text);
	const auto textX = cx - textW * 0.5;
	const auto textBaselineY = cy - (settings.audioEnabled ? 8.0 : -fm.ascent() * 0.35);

	if (g > 0.005) {
		const auto glowAlpha = int(std::lround(std::clamp(48.0 * g, 0.0, 90.0)));
		p.setPen(QColor(255, 255, 255, glowAlpha));
		for (const auto dx : { -1.5, 0.0, 1.5 }) {
			for (const auto dy : { -1.5, 0.0, 1.5 }) {
				if (dx != 0.0 || dy != 0.0) {
					p.drawText(QPointF(textX + dx, textBaselineY + dy), text);
				}
			}
		}
	}
	p.setPen(QColor(255, 255, 255, 245));
	p.drawText(QPointF(textX, textBaselineY), text);

	if (settings.audioEnabled) {
		const auto visW = 220.0;
		const auto visH = 38.0;
		const auto visRect = QRectF(
			cx - visW * 0.5,
			textBaselineY + 14.0,
			visW,
			visH);
		state.paintVisualizer(p, visRect, settings);
	}

	p.restore();
}

void PaintDialogsOverlay(
		not_null<QWidget*> widget,
		QPainter &p,
		QRect clip,
		int viewportHeight) {
	const auto settings = CurrentSettings();
	if (!settings.enabled || !settings.showParticlesInDialogs) {
		return;
	}
	auto &mgr = HostManager::Instance();
	auto &state = mgr.stateFor(widget, SceneState::Kind::Dialogs);
	const auto vh = std::max(viewportHeight, 200);
	state.ensureSize(widget->width(), vh, std::max(10, settings.particleCount / 3));

	p.save();
	p.setClipRect(clip);
	p.setRenderHint(QPainter::Antialiasing, true);
	const auto yOffset = double(std::max(0, -widget->y()));
	state.paintParticles(p, settings, 0.36, yOffset);
	p.restore();
}

void PaintPlayerVisualizer(
		not_null<QWidget*> widget,
		QPainter &p,
		QRect area) {
	const auto settings = CurrentSettings();
	if (!settings.enabled || !settings.audioEnabled || area.width() < 60) {
		return;
	}
	auto &mgr = HostManager::Instance();
	auto &state = mgr.stateFor(widget, SceneState::Kind::Player);
	if (!state.shouldAnimatePlayer(settings)) {
		return;
	}

	p.save();
	p.setRenderHint(QPainter::Antialiasing, true);
	state.paintVisualizer(p, QRectF(area), settings, 0.38);
	p.restore();
}

} // namespace Senta
