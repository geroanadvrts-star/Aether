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
#include <QtGui/QLinearGradient>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QPixmap>
#include <QtGui/QRadialGradient>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

#include <array>
#include <cmath>
#include <random>
#include <vector>

namespace Senta {
namespace {

constexpr auto kFrameIntervalMs = 33; // ~30 FPS base clock
constexpr auto kMaxDtSeconds = 0.066;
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
	bool coolTint = false;
	double weight = 1.;
};

const std::array<AmbientGlow, 4> kAmbientGlows = {{
	{ 0.20, 0.28, 0.11, 0.08, 0.16, 0.12, 0.0, 0.34, 0.32, true, 1.00 },
	{ 0.52, 0.22, 0.13, 0.08, 0.11, 0.15, 1.9, 0.38, 0.26, false, 0.88 },
	{ 0.28, 0.76, 0.12, 0.09, 0.14, 0.10, 3.5, 0.35, 0.28, true, 0.92 },
	{ 0.82, 0.26, 0.09, 0.11, 0.12, 0.16, 5.1, 0.30, 0.35, false, 0.82 },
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

class SpriteCache final {
public:
	static SpriteCache &Instance() {
		static SpriteCache instance;
		return instance;
	}

	const QPixmap &glowWhite() {
		if (_glowWhite.isNull()) {
			_glowWhite = makeGlowSprite(QColor(255, 255, 255));
		}
		return _glowWhite;
	}

	const QPixmap &glowCool() {
		if (_glowCool.isNull()) {
			_glowCool = makeGlowSprite(QColor(230, 240, 255));
		}
		return _glowCool;
	}

	const QPixmap &particle() {
		if (_particle.isNull()) {
			constexpr auto kSize = 16;
			QPixmap pm(kSize, kSize);
			pm.fill(Qt::transparent);
			QPainter p(&pm);
			p.setRenderHint(QPainter::Antialiasing, true);
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(255, 255, 255, 255));
			p.drawEllipse(QRectF(1.5, 1.5, kSize - 3.0, kSize - 3.0));
			_particle = pm;
		}
		return _particle;
	}

	const QPixmap &logo(
			const QString &text,
			int glowIntensity,
			int pixelSize,
			qreal dpr) {
		const auto safeDpr = std::max<qreal>(1.0, dpr);
		if (!_logo.isNull()
			&& _logoText == text
			&& _logoGlow == glowIntensity
			&& _logoPixelSize == pixelSize
			&& std::abs(_logoDpr - safeDpr) < 0.01) {
			return _logo;
		}

		const auto font = ResolveLogoFont(pixelSize);
		const auto fm = QFontMetricsF(font);
		const auto textW = fm.horizontalAdvance(text);
		const auto textH = fm.height();
		constexpr auto kPad = 12.0;
		const auto logicalSize = QSize(
			int(std::ceil(textW + kPad * 2.0)),
			int(std::ceil(textH + kPad * 2.0)));

		QPixmap pm(
			int(std::ceil(logicalSize.width() * safeDpr)),
			int(std::ceil(logicalSize.height() * safeDpr)));
		pm.setDevicePixelRatio(safeDpr);
		pm.fill(Qt::transparent);

		QPainter p(&pm);
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setRenderHint(QPainter::TextAntialiasing, true);
		p.setFont(font);

		const auto baselineY = kPad + fm.ascent();
		const auto g = std::clamp(glowIntensity / 100.0, 0.0, 1.0);
		if (g > 0.005) {
			const auto glowAlpha = int(std::lround(std::clamp(50.0 * g, 0.0, 95.0)));
			p.setPen(QColor(255, 255, 255, glowAlpha));
			for (const auto dx : { -1.5, 0.0, 1.5 }) {
				for (const auto dy : { -1.5, 0.0, 1.5 }) {
					if (dx != 0.0 || dy != 0.0) {
						p.drawText(QPointF(kPad + dx, baselineY + dy), text);
					}
				}
			}
		}
		p.setPen(QColor(255, 255, 255, 250));
		p.drawText(QPointF(kPad, baselineY), text);

		_logo = pm;
		_logoText = text;
		_logoGlow = glowIntensity;
		_logoPixelSize = pixelSize;
		_logoDpr = safeDpr;
		return _logo;
	}

private:
	static QPixmap makeGlowSprite(const QColor &tint) {
		constexpr auto kSize = 192;
		QPixmap pm(kSize, kSize);
		pm.fill(Qt::transparent);
		QPainter p(&pm);
		const auto center = QPointF(kSize * 0.5, kSize * 0.5);
		const auto radius = kSize * 0.5;
		QRadialGradient grad(center, radius);
		auto c0 = tint;
		c0.setAlpha(255);
		auto c1 = tint;
		c1.setAlpha(140);
		auto c2 = tint;
		c2.setAlpha(46);
		auto c3 = tint;
		c3.setAlpha(0);
		grad.setColorAt(0.0, c0);
		grad.setColorAt(0.35, c1);
		grad.setColorAt(0.70, c2);
		grad.setColorAt(1.0, c3);
		p.setPen(Qt::NoPen);
		p.setBrush(grad);
		p.drawRect(0, 0, kSize, kSize);
		return pm;
	}

	QPixmap _glowWhite;
	QPixmap _glowCool;
	QPixmap _particle;
	QPixmap _logo;
	QString _logoText;
	int _logoGlow = -1;
	int _logoPixelSize = 0;
	qreal _logoDpr = 1.0;

};

class SceneState final {
public:
	enum class Kind {
		Chat,
		Dialogs,
		Panel,
		Player,
	};

	explicit SceneState(Kind kind) : _kind(kind) {
		_smoothSpectrum.fill(0.f);
	}

	Kind kind() const {
		return _kind;
	}

	void setOpenChatMode(bool openChat, QRect visualizerDirtyRect) {
		_isOpenChat = openChat;
		_openChatDirtyRect = visualizerDirtyRect;
	}

	bool isOpenChat() const {
		return _isOpenChat;
	}

	QRect openChatDirtyRect() const {
		return _openChatDirtyRect;
	}

	bool isAudioActiveOrDecaying() const {
		return _audioActive || !_audioSettled;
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
		if (_kind == Kind::Panel || _kind == Kind::Dialogs) {
			return;
		}
		if (_width <= 0 || _height <= 0) {
			return;
		}
		syncParticleCount(settings.particleCount);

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

		advanceAudio(dt, settings);
	}

	void advanceAudio(double dt, const Settings &settings) {
		if (!settings.audioEnabled) {
			_smoothSpectrum.fill(0.f);
			_audioActive = false;
			_audioSettled = true;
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

	void paintGlows(
			QPainter &p,
			double tSec,
			const Settings &settings,
			double alphaScale = 1.0,
			double yOffset = 0.0) const {
		const auto strength = (settings.bgGlowIntensity / 100.0) * alphaScale;
		if (strength <= 0.005 || _width <= 0 || _height <= 0) {
			return;
		}
		auto &sprites = SpriteCache::Instance();
		const auto &cool = sprites.glowCool();
		const auto &white = sprites.glowWhite();
		const auto minDim = double(std::min(_width, _height));

		p.save();
		// Soft radial sprites do not need expensive CPU bilinear filtering.
		p.setRenderHint(QPainter::SmoothPixmapTransform, false);
		for (const auto &orb : kAmbientGlows) {
			const auto gx = (orb.baseX + std::sin(tSec * orb.speedX + orb.phase) * orb.ampX) * _width;
			const auto gy = (orb.baseY + std::cos(tSec * orb.speedY + orb.phase * 1.3) * orb.ampY) * _height + yOffset;
			const auto pulse = 0.72 + 0.28 * std::sin(tSec * orb.pulseSpeed + orb.phase);
			const auto r = orb.radiusFrac * minDim * (0.92 + 0.12 * pulse);
			const auto alpha = std::clamp(0.18 * strength * orb.weight * pulse, 0.0, 1.0);
			if (alpha <= 0.002) {
				continue;
			}
			const auto &sprite = orb.coolTint ? cool : white;
			p.setOpacity(alpha);
			p.drawPixmap(QRectF(gx - r, gy - r, r * 2.0, r * 2.0), sprite, sprite.rect());
		}
		p.restore();
	}

	void paintParticles(
			QPainter &p,
			const Settings &settings,
			double alphaScale = 1.0,
			double yOffset = 0.0) const {
		const auto szScale = settings.particleSize / 100.0;
		const auto &sprite = SpriteCache::Instance().particle();
		const auto srcRect = QRectF(sprite.rect());

		p.save();
		p.setRenderHint(QPainter::SmoothPixmapTransform, false);
		for (const auto &pt : _particles) {
			const auto twinkle = 0.78 + 0.22 * std::sin(pt.twinklePhase);
			const auto alpha = std::clamp(pt.baseAlpha * twinkle, 0.25, 1.0) * alphaScale;
			const auto r = std::max(0.75, pt.radius * szScale);
			p.setOpacity(alpha);
			p.drawPixmap(
				QRectF(pt.x - r, pt.y + yOffset - r, r * 2.0, r * 2.0),
				sprite,
				srcRect);
		}
		p.restore();
	}

	void paintEmblemAndVisualizer(
			QPainter &p,
			double tSec,
			qreal dpr,
			const QRect &area,
			const Settings &settings,
			bool showLogo,
			bool showVisualizer,
			double logoOpacity,
			double visualizerOpacity,
			int logoPixelSize,
			double visW,
			double visH) const {
		if (!showLogo && !showVisualizer) {
			return;
		}
		const auto cx = double(area.center().x());
		const auto cy = double(area.center().y());
		const auto g = settings.logoGlowIntensity / 100.0;

		p.save();
		p.setRenderHint(QPainter::SmoothPixmapTransform, false);

		if (showLogo && g > 0.005) {
			const auto breath = 0.5 - 0.5 * std::cos(tSec * (kTwoPi / 6.0));
			const auto scale = 0.96 + 0.10 * breath;
			const auto glowOpacity = (0.65 + 0.25 * breath) * 0.22 * g * logoOpacity;
			const auto rx = 180.0 * scale * (double(logoPixelSize) / 46.0);
			const auto ry = 92.0 * scale * (double(logoPixelSize) / 46.0);
			const auto &glowSprite = SpriteCache::Instance().glowCool();
			p.setOpacity(std::clamp(glowOpacity, 0.0, 1.0));
			p.drawPixmap(
				QRectF(cx - rx, cy - ry, rx * 2.0, ry * 2.0),
				glowSprite,
				glowSprite.rect());
		}

		auto visTop = cy - visH * 0.5;
		if (showLogo) {
			const auto &logoPm = SpriteCache::Instance().logo(
				settings.logoText,
				settings.logoGlowIntensity,
				logoPixelSize,
				dpr);
			const auto logicalSize = logoPm.deviceIndependentSize();
			const auto logoY = showVisualizer
				? (cy - logicalSize.height() * 0.68)
				: (cy - logicalSize.height() * 0.5);
			p.setOpacity(logoOpacity);
			p.drawPixmap(QPointF(cx - logicalSize.width() * 0.5, logoY), logoPm);
			visTop = logoY + logicalSize.height() - 4.0;
		}

		if (showVisualizer) {
			p.setOpacity(1.0);
			paintVisualizer(
				p,
				QRectF(cx - visW * 0.5, visTop, visW, visH),
				settings,
				visualizerOpacity);
		}

		p.restore();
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
			p.save();
			p.setRenderHint(QPainter::Antialiasing, true);
			QPen pen(QColor(255, 255, 255, int(std::lround(255.0 * std::clamp(baseAlphaScale, 0.0, 1.0)))), 1.8);
			pen.setCapStyle(Qt::RoundCap);
			p.setPen(pen);
			p.setBrush(Qt::NoBrush);
			p.drawPath(path);
			p.restore();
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
			const auto barH = std::max(2.5, clamped * (ah - 3.0));
			const auto y = (settings.audioStyle == AudioStyle::Mirror)
				? (rect.top() + (ah - barH) * 0.5)
				: (rect.top() + ah - barH - 1.5);
			// Crisp bright white bars (#FFFFFF).
			const auto alpha = std::clamp((0.62 + clamped * 0.38) * baseAlphaScale, 0.0, 1.0);
			p.fillRect(
				QRectF(x, y, barW, barH),
				QColor(255, 255, 255, int(std::lround(alpha * 255.0))));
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
	bool _isOpenChat = false;
	QRect _openChatDirtyRect;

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
		++_tickCount;

		// Never contend with active mouse drag / selection / resize.
		if (QApplication::mouseButtons() != Qt::NoButton) {
			return;
		}

		const auto tSec = nowMs / 1000.0;
		const auto settings = CurrentSettings();
		const auto globalCursor = QCursor::pos();

		// Collect visible UI panels and stagger updates (1 panel every 2nd tick)
		// to eliminate simultaneous multi-widget paint spikes.
		std::vector<QWidget*> visiblePanels;

		for (auto &entry : _entries) {
			auto *w = entry.widget;
			if (!w || !w->isVisible()) {
				continue;
			}
			const auto *win = w->window();
			if (win && win->isMinimized()) {
				continue;
			}
			const auto isActiveWin = !win || win->isActiveWindow();
			if (!isActiveWin && (_tickCount % 8) != 0) {
				continue;
			}

			const auto kind = entry.state->kind();
			if (kind == SceneState::Kind::Player) {
				entry.state->advance(dt, tSec, settings, std::nullopt);
				if (entry.state->shouldAnimatePlayer(settings)) {
					w->update();
				}
				continue;
			}
			if (!settings.enabled) {
				continue;
			}
			if (kind == SceneState::Kind::Dialogs) {
				// Never force timer repaints on the heavy scrollable chat list;
				// it renders cosmic stars & glow naturally on scroll/hover/updates.
				continue;
			}
			if (kind == SceneState::Kind::Panel) {
				if (settings.uiGlowEnabled) {
					visiblePanels.push_back(w);
				}
				continue;
			}

			// Chat background / empty chat screen.
			if (!settings.showParticlesInChat) {
				if (settings.audioEnabled && settings.showVisualizerInChat) {
					entry.state->advanceAudio(dt, settings);
					if (entry.state->isAudioActiveOrDecaying()) {
						const auto dirty = entry.state->openChatDirtyRect();
						if (entry.state->isOpenChat() && !dirty.isEmpty()) {
							w->update(dirty);
						} else {
							w->update();
						}
					}
				}
				continue;
			}

			std::optional<QPointF> cursorLocal;
			if (settings.mouseInteract && isActiveWin) {
				const auto local = w->mapFromGlobal(globalCursor);
				if (w->rect().contains(local)) {
					cursorLocal = QPointF(local);
				}
			}

			if (entry.state->isOpenChat()) {
				// Open chat has HistoryInner message bubbles on top:
				// update full background at ~15 FPS, and update only the small
				// visualizer dirty rect on odd frames when audio is active (~30 FPS).
				if ((_tickCount & 1) == 0) {
					entry.state->advance(dt * 2.0, tSec, settings, cursorLocal);
					w->update();
				} else if (settings.audioEnabled && settings.showVisualizerInChat) {
					entry.state->advanceAudio(dt, settings);
					if (entry.state->isAudioActiveOrDecaying()) {
						const auto dirty = entry.state->openChatDirtyRect();
						if (!dirty.isEmpty()) {
							w->update(dirty);
						}
					}
				}
			} else {
				// Empty chat screen has no messages on top: full 30 FPS.
				entry.state->advance(dt, tSec, settings, cursorLocal);
				w->update();
			}
		}

		if (!visiblePanels.empty() && (_tickCount & 1) == 0) {
			const auto idx = _panelCursor % visiblePanels.size();
			++_panelCursor;
			visiblePanels[idx]->update();
		}
	}

	std::vector<Entry> _entries;
	QTimer _timer;
	bool _timerConnected = false;
	QElapsedTimer _clock;
	qint64 _lastMs = 0;
	quint64 _tickCount = 0;
	size_t _panelCursor = 0;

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
	p.setClipRect(clip);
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
	if (!settings.enabled || (!settings.logoEnabled && !settings.audioEnabled)) {
		return;
	}
	auto &mgr = HostManager::Instance();
	auto &state = mgr.stateFor(widget, SceneState::Kind::Chat);
	state.setOpenChatMode(false, QRect());

	state.paintEmblemAndVisualizer(
		p,
		mgr.elapsedSeconds(),
		widget->devicePixelRatioF(),
		area,
		settings,
		settings.logoEnabled,
		settings.audioEnabled,
		1.0,
		1.0,
		46,
		220.0,
		38.0);
}

void PaintOpenChatOverlay(
		not_null<QWidget*> widget,
		QPainter &p,
		QRect area) {
	const auto settings = CurrentSettings();
	auto &mgr = HostManager::Instance();
	auto &state = mgr.stateFor(widget, SceneState::Kind::Chat);
	if (!settings.enabled || (!settings.showVisualizerInChat && !settings.showLogoInOpenChat)) {
		state.setOpenChatMode(true, QRect());
		return;
	}
	const auto showLogo = settings.showLogoInOpenChat && settings.logoEnabled;
	const auto showVis = settings.showVisualizerInChat && settings.audioEnabled;
	if (!showLogo && !showVis) {
		state.setOpenChatMode(true, QRect());
		return;
	}
	if (area.width() < 200 || area.height() < 160) {
		state.setOpenChatMode(true, QRect());
		return;
	}

	const auto centerX = (area.width() >= 540)
		? int(std::lround(area.width() * 0.74))
		: area.center().x();
	const auto centerY = int(std::lround(area.height() * 0.72));
	const auto emblemBox = QRect(centerX - 160, centerY - 80, 320, 160);
	state.setOpenChatMode(true, emblemBox);

	state.paintEmblemAndVisualizer(
		p,
		mgr.elapsedSeconds(),
		widget->devicePixelRatioF(),
		emblemBox,
		settings,
		showLogo,
		showVis,
		0.58,
		1.0,
		40,
		210.0,
		34.0);
}

void PaintDialogsOverlay(
		not_null<QWidget*> widget,
		QPainter &p,
		QRect clip,
		int viewportHeight) {
	const auto settings = CurrentSettings();
	if (!settings.enabled || (!settings.showParticlesInDialogs && !settings.uiGlowEnabled)) {
		return;
	}
	auto &mgr = HostManager::Instance();
	auto &state = mgr.stateFor(widget, SceneState::Kind::Dialogs);
	const auto vh = std::max(viewportHeight, 200);
	state.ensureSize(widget->width(), vh, std::max(10, settings.particleCount / 3));

	const auto yOffset = double(std::max(0, -widget->y()));
	p.save();
	p.setClipRect(clip);
	if (settings.uiGlowEnabled) {
		state.paintGlows(p, mgr.elapsedSeconds(), settings, 0.38, yOffset);
	}
	if (settings.showParticlesInDialogs) {
		state.paintParticles(p, settings, 0.34, yOffset);
	}
	p.restore();
}

void PaintPanelGlow(
		not_null<QWidget*> widget,
		QPainter &p,
		QRect area,
		PanelGlowEdge edge) {
	const auto settings = CurrentSettings();
	if (!settings.enabled || !settings.uiGlowEnabled || area.isEmpty()) {
		return;
	}
	auto &mgr = HostManager::Instance();
	mgr.stateFor(widget, SceneState::Kind::Panel);
	const auto tSec = mgr.elapsedSeconds();
	const auto strength = std::max(0.25, settings.bgGlowIntensity / 100.0);

	auto &sprites = SpriteCache::Instance();
	const auto &cool = sprites.glowCool();
	const auto &white = sprites.glowWhite();

	p.save();
	p.setClipRect(area);
	p.setRenderHint(QPainter::SmoothPixmapTransform, false);

	const auto maxDim = double(std::max(area.width(), area.height()));
	const auto r1 = std::max(70.0, maxDim * 0.42);
	const auto x1 = area.left() + (0.28 + 0.18 * std::sin(tSec * 0.35)) * area.width();
	const auto y1 = area.top() + (0.50 + 0.25 * std::cos(tSec * 0.28)) * area.height();
	const auto a1 = std::clamp(0.11 * strength, 0.0, 0.25);
	p.setOpacity(a1);
	p.drawPixmap(QRectF(x1 - r1, y1 - r1, r1 * 2.0, r1 * 2.0), cool, cool.rect());

	const auto r2 = std::max(60.0, maxDim * 0.34);
	const auto x2 = area.left() + (0.74 + 0.16 * std::cos(tSec * 0.27 + 1.7)) * area.width();
	const auto y2 = area.top() + (0.50 + 0.25 * std::sin(tSec * 0.33 + 1.1)) * area.height();
	const auto a2 = std::clamp(0.09 * strength, 0.0, 0.22);
	p.setOpacity(a2);
	p.drawPixmap(QRectF(x2 - r2, y2 - r2, r2 * 2.0, r2 * 2.0), white, white.rect());

	if (edge == PanelGlowEdge::Bottom || edge == PanelGlowEdge::Top) {
		const auto y = (edge == PanelGlowEdge::Bottom)
			? (area.bottom() - 0.5)
			: (area.top() + 0.5);
		const auto center = 0.5 + 0.26 * std::sin(tSec * 0.55);
		QLinearGradient lineGrad(area.left(), y, area.right(), y);
		lineGrad.setColorAt(0.0, QColor(255, 255, 255, 0));
		lineGrad.setColorAt(std::clamp(center - 0.25, 0.01, 0.98), QColor(225, 235, 255, 16));
		lineGrad.setColorAt(std::clamp(center, 0.02, 0.99), QColor(255, 255, 255, int(std::lround(46.0 * strength))));
		lineGrad.setColorAt(std::clamp(center + 0.25, 0.02, 0.99), QColor(225, 235, 255, 16));
		lineGrad.setColorAt(1.0, QColor(255, 255, 255, 0));
		p.setOpacity(1.0);
		p.setPen(QPen(QBrush(lineGrad), 1.0));
		p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
	} else if (edge == PanelGlowEdge::Right) {
		const auto x = area.right() - 0.5;
		const auto center = 0.5 + 0.26 * std::sin(tSec * 0.45);
		QLinearGradient lineGrad(x, area.top(), x, area.bottom());
		lineGrad.setColorAt(0.0, QColor(255, 255, 255, 0));
		lineGrad.setColorAt(std::clamp(center - 0.25, 0.01, 0.98), QColor(225, 235, 255, 16));
		lineGrad.setColorAt(std::clamp(center, 0.02, 0.99), QColor(255, 255, 255, int(std::lround(44.0 * strength))));
		lineGrad.setColorAt(std::clamp(center + 0.25, 0.02, 0.99), QColor(225, 235, 255, 16));
		lineGrad.setColorAt(1.0, QColor(255, 255, 255, 0));
		p.setOpacity(1.0);
		p.setPen(QPen(QBrush(lineGrad), 1.0));
		p.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
	}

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
	state.paintVisualizer(p, QRectF(area), settings, 0.85);
	p.restore();
}

} // namespace Senta
