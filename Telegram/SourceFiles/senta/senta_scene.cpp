/*
This file is part of Aether, a Telegram Desktop fork.
*/
#include "senta/senta_scene.h"

#include "senta/senta_audio_analyzer.h"
#include "senta/senta_settings.h"
#include "styles/palette.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QTimer>
#include <QtGui/QCursor>
#include <QtGui/QFontDatabase>
#include <QtGui/QFontMetricsF>
#include <QtGui/QImage>
#include <QtGui/QLinearGradient>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QPixmap>
#include <QtGui/QRadialGradient>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

#include <array>
#include <cmath>
#include <deque>
#include <random>
#include <vector>

namespace Senta {
namespace {

constexpr auto kFrameIntervalMs = 16; // ~60 FPS smooth clock
constexpr auto kMaxDtSeconds = 0.05;
constexpr auto kInteractRadius = 115.0;
constexpr auto kTwoPi = 2.0 * 3.14159265358979323846;

uint32_t Hash2D(int x, int y, uint32_t seed = 0) {
	auto h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + seed * 1442695041u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return h ^ (h >> 16);
}

double HashUnit(int x, int y, uint32_t seed = 0) {
	return double(Hash2D(x, y, seed) & 0x00FFFFFFu) / double(0x01000000u);
}

bool IsDarkPalette() {
	return st::dialogsBg->c.lightness() < 128;
}

QColor ParseOrDefault(const QString &hex, const QColor &fallback) {
	if (!hex.isEmpty()) {
		const auto c = QColor(hex);
		if (c.isValid()) {
			return c;
		}
	}
	return fallback;
}

QColor ResolveGlowColor(const Settings &s, bool isDark, bool cool) {
	const auto fallback = isDark
		? (cool ? QColor(230, 240, 255) : QColor(255, 255, 255))
		: (cool ? QColor(68, 132, 255) : QColor(132, 114, 255));
	const auto base = ParseOrDefault(s.glowColor, fallback);
	return (cool && !s.glowColor.isEmpty()) ? base.lighter(115) : base;
}

QColor ResolveHaloColor(const Settings &s, bool isDark) {
	return ParseOrDefault(
		s.cursorFieldColor,
		isDark ? QColor(255, 255, 255) : QColor(59, 130, 246));
}

QColor ResolveVisualizerColor(const Settings &s, bool isDark) {
	return ParseOrDefault(
		s.visualizerColor,
		isDark ? QColor(255, 255, 255) : QColor(37, 99, 235));
}

QColor ResolveSpecColor(const Settings &s, bool isDark) {
	return ParseOrDefault(
		s.specColor,
		isDark ? QColor(255, 255, 255) : QColor(80, 125, 210));
}

QColor ResolveParticleColor(const Settings &s, bool isDark) {
	return ResolveSpecColor(s, isDark);
}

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

	const QPixmap &glowPrimary(const QColor &tint) {
		if (_glowWhite.isNull() || _glowWhiteColor != tint) {
			_glowWhite = makeGlowSprite(tint);
			_glowWhiteColor = tint;
		}
		return _glowWhite;
	}

	const QPixmap &glowSecondary(const QColor &tint) {
		if (_glowCool.isNull() || _glowCoolColor != tint) {
			_glowCool = makeGlowSprite(tint);
			_glowCoolColor = tint;
		}
		return _glowCool;
	}

	const QPixmap &particle(const QColor &tint) {
		if (_particle.isNull() || _particleColor != tint) {
			constexpr auto kSize = 16;
			QPixmap pm(kSize, kSize);
			pm.fill(Qt::transparent);
			QPainter p(&pm);
			p.setRenderHint(QPainter::Antialiasing, true);
			p.setPen(Qt::NoPen);
			p.setBrush(tint);
			p.drawEllipse(QRectF(1.5, 1.5, kSize - 3.0, kSize - 3.0));
			_particle = pm;
			_particleColor = tint;
		}
		return _particle;
	}

	const QPixmap &logo(
			const QString &text,
			int glowIntensity,
			int pixelSize,
			qreal dpr,
			const QColor &textColor) {
		const auto safeDpr = std::max<qreal>(1.0, dpr);
		if (!_logo.isNull()
			&& _logoText == text
			&& _logoGlow == glowIntensity
			&& _logoPixelSize == pixelSize
			&& _logoColor == textColor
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
			const auto glowAlpha = int(std::lround(std::clamp(44.0 * g, 0.0, 88.0)));
			auto glowCol = textColor;
			glowCol.setAlpha(glowAlpha);
			p.setPen(glowCol);
			for (const auto dx : { -1.5, 0.0, 1.5 }) {
				for (const auto dy : { -1.5, 0.0, 1.5 }) {
					if (dx != 0.0 || dy != 0.0) {
						p.drawText(QPointF(kPad + dx, baselineY + dy), text);
					}
				}
			}
		}
		auto mainCol = textColor;
		mainCol.setAlpha(250);
		p.setPen(mainCol);
		p.drawText(QPointF(kPad, baselineY), text);

		_logo = pm;
		_logoText = text;
		_logoGlow = glowIntensity;
		_logoPixelSize = pixelSize;
		_logoColor = textColor;
		_logoDpr = safeDpr;
		return _logo;
	}

private:
	static QPixmap makeGlowSprite(const QColor &tint) {
		constexpr auto kSize = 256;
		QImage img(kSize, kSize, QImage::Format_ARGB32_Premultiplied);
		img.fill(Qt::transparent);
		const auto half = kSize * 0.5;
		const auto invHalf = 1.0 / half;
		const auto tr = double(tint.red());
		const auto tg = double(tint.green());
		const auto tb = double(tint.blue());

		for (auto y = 0; y < kSize; ++y) {
			auto *row = reinterpret_cast<QRgb*>(img.scanLine(y));
			const auto dy = (y + 0.5 - half) * invHalf;
			for (auto x = 0; x < kSize; ++x) {
				const auto dx = (x + 0.5 - half) * invHalf;
				const auto d = std::sqrt(dx * dx + dy * dy);
				if (d >= 1.0) {
					row[x] = 0;
					continue;
				}
				const auto f = 1.0 - d;
				// Smooth C2 falloff + subtle triangular dither to eliminate 8-bit banding.
				const auto falloff = f * f * f * (3.0 - 2.0 * f);
				const auto dither = (HashUnit(x, y, 1) + HashUnit(x, y, 2) - 1.0) * 0.65;
				const auto a = std::clamp(int(std::lround(falloff * 255.0 + dither)), 0, 255);
				const auto r = (int(std::lround(tr)) * a + 127) / 255;
				const auto g = (int(std::lround(tg)) * a + 127) / 255;
				const auto b = (int(std::lround(tb)) * a + 127) / 255;
				row[x] = qRgba(r, g, b, a);
			}
		}
		return QPixmap::fromImage(img);
	}

	QPixmap _glowWhite;
	QColor _glowWhiteColor;
	QPixmap _glowCool;
	QColor _glowCoolColor;
	QPixmap _particle;
	QColor _particleColor;
	QPixmap _logo;
	QString _logoText;
	int _logoGlow = -1;
	int _logoPixelSize = 0;
	QColor _logoColor;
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

	void promoteKind(Kind kind) {
		if (_kind == Kind::Panel && (kind == Kind::Player || kind == Kind::Chat)) {
			_kind = kind;
		}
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
		advanceAudio(dt, settings);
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

		if (settings.cursorEffect != CursorEffect::None && cursorLocal.has_value()) {
			if (!_ringInitialized) {
				_ringPos = *cursorLocal;
				_ringInitialized = true;
			} else {
				const auto speedNorm = std::clamp(settings.cursorFollowSpeed, 10, 100) / 100.0;
				const auto followRate = 1.5 + speedNorm * 18.5;
				const auto follow = 1.0 - std::exp(-followRate * dt);
				_ringPos += (*cursorLocal - _ringPos) * follow;
			}
			_ringPresence = std::min(1.0, _ringPresence + dt * 4.5);
			if (settings.cursorEffect == CursorEffect::CometTrail) {
				_trail.push_front({ _ringPos, tSec });
				while (_trail.size() > 36) {
					_trail.pop_back();
				}
			}
		} else {
			_ringPresence = std::max(0.0, _ringPresence - dt * 2.2);
			if (_ringPresence <= 0.01) {
				_trail.clear();
			}
		}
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
			double yOffset = 0.0,
			QPointF winOffset = QPointF(),
			QSize winSize = QSize()) const {
		const auto strength = (settings.bgGlowIntensity / 100.0) * alphaScale;
		if (strength <= 0.005) {
			return;
		}
		const auto canvasW = (winSize.width() > 0) ? double(winSize.width()) : double(_width);
		const auto canvasH = (winSize.height() > 0) ? double(winSize.height()) : double(_height);
		if (canvasW <= 0.0 || canvasH <= 0.0) {
			return;
		}
		const auto isDark = IsDarkPalette();
		auto &sprites = SpriteCache::Instance();
		const auto &cool = sprites.glowSecondary(ResolveGlowColor(settings, isDark, true));
		const auto &white = sprites.glowPrimary(ResolveGlowColor(settings, isDark, false));
		const auto minDim = std::min(canvasW, canvasH);

		p.save();
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);
		for (const auto &orb : kAmbientGlows) {
			// Keep radius & opacity steady and only drift position smoothly at 60 FPS
			// so 8-bit framebuffer quantization never causes 2 FPS shrinking steps.
			const auto gx = (orb.baseX + std::sin(tSec * orb.speedX + orb.phase) * orb.ampX) * canvasW - winOffset.x();
			const auto gy = (orb.baseY + std::cos(tSec * orb.speedY + orb.phase * 1.3) * orb.ampY) * canvasH - winOffset.y() + yOffset;
			const auto r = orb.radiusFrac * minDim;
			const auto baseAlpha = isDark ? 0.16 : 0.36;
			const auto alpha = std::clamp(baseAlpha * strength * orb.weight, 0.0, 1.0);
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
		const auto &sprite = SpriteCache::Instance().particle(
			ResolveParticleColor(settings, IsDarkPalette()));
		const auto srcRect = QRectF(sprite.rect());

		p.save();
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);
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

	void paintAntigravityField(
			QPainter &p,
			double tSec,
			const Settings &settings) const {
		if (settings.cursorEffect == CursorEffect::None
			|| _ringPresence <= 0.01
			|| _width <= 0
			|| _height <= 0) {
			return;
		}
		const auto densityNorm = std::clamp(settings.cursorFieldDensity, 15, 100) / 100.0;
		const auto sizeScale = std::clamp(settings.cursorFieldSize, 40, 200) / 100.0;
		const auto haloBase = ResolveHaloColor(settings, IsDarkPalette());
		const auto rx = _ringPos.x();
		const auto ry = _ringPos.y();

		p.save();
		p.setRenderHint(QPainter::Antialiasing, true);

		if (settings.cursorEffect == CursorEffect::SonarRipples) {
			p.setBrush(Qt::NoBrush);
			const auto ringCount = std::clamp(int(std::lround(3 + densityNorm * 5.0)), 3, 8);
			const auto maxR = 360.0 * (0.7 + 0.45 * sizeScale);
			QPen pen;
			for (auto i = 0; i < ringCount; ++i) {
				const auto phase = std::fmod(tSec * 0.42 + double(i) / double(ringCount), 1.0);
				const auto r = 18.0 + phase * maxR;
				const auto fade = std::sin(phase * 3.14159265358979323846) * (1.0 - phase * 0.45);
				const auto alpha = int(std::lround(std::clamp(fade * _ringPresence * 0.85, 0.0, 0.92) * 255.0));
				if (alpha <= 2) {
					continue;
				}
				pen.setColor(QColor(haloBase.red(), haloBase.green(), haloBase.blue(), alpha));
				pen.setWidthF(std::max(1.0, (2.2 - phase * 1.1) * sizeScale));
				p.setPen(pen);
				p.drawEllipse(QPointF(rx, ry), r, r);
			}
			p.restore();
			return;
		}

		if (settings.cursorEffect == CursorEffect::CometTrail) {
			if (_trail.size() >= 2) {
				QPen pen;
				pen.setCapStyle(Qt::RoundCap);
				const auto count = int(_trail.size());
				for (auto i = 0; i < count - 1; ++i) {
					const auto frac = 1.0 - double(i) / double(count - 1);
					const auto alpha = int(std::lround(std::clamp(frac * frac * _ringPresence * 0.92, 0.0, 0.95) * 255.0));
					pen.setColor(QColor(haloBase.red(), haloBase.green(), haloBase.blue(), alpha));
					pen.setWidthF(std::max(1.0, (1.2 + 7.5 * frac) * sizeScale));
					p.setPen(pen);
					p.drawLine(_trail[i].pos, _trail[i + 1].pos);
				}
				// Subtle sparkling embers along the comet tail.
				const auto sparkStep = std::max(1, int(std::lround(4.0 - densityNorm * 2.5)));
				p.setPen(Qt::NoPen);
				for (auto i = 0; i < count; i += sparkStep) {
					const auto frac = 1.0 - double(i) / double(count);
					const auto ox = (HashUnit(i, int(tSec * 12), 7) - 0.5) * 26.0 * (1.0 - frac * 0.5);
					const auto oy = (HashUnit(i, int(tSec * 12), 19) - 0.5) * 26.0 * (1.0 - frac * 0.5);
					const auto sr = std::max(1.0, (1.2 + 2.2 * frac) * sizeScale);
					const auto sa = int(std::lround(std::clamp(frac * _ringPresence * 0.85, 0.0, 0.92) * 255.0));
					p.setBrush(QColor(haloBase.red(), haloBase.green(), haloBase.blue(), sa));
					p.drawEllipse(_trail[i].pos + QPointF(ox, oy), sr, sr);
				}
			}
			p.restore();
			return;
		}

		if (settings.cursorEffect == CursorEffect::ConstellationWeb) {
			const auto cell = 92.0 - densityNorm * 46.0;
			constexpr auto kMaxR = 300.0;
			const auto minCx = std::max(0, int(std::floor((rx - kMaxR) / cell)));
			const auto maxCx = std::min(int(std::ceil(_width / cell)), int(std::ceil((rx + kMaxR) / cell)));
			const auto minCy = std::max(0, int(std::floor((ry - kMaxR) / cell)));
			const auto maxCy = std::min(int(std::ceil(_height / cell)), int(std::ceil((ry + kMaxR) / cell)));

			struct Node {
				QPointF pos;
				double weight = 0.;
			};
			std::vector<Node> nodes;
			nodes.reserve(64);
			for (auto cy = minCy; cy <= maxCy; ++cy) {
				for (auto cx = minCx; cx <= maxCx; ++cx) {
					const auto jx = (HashUnit(cx, cy, 31) - 0.5) * 0.72 * cell;
					const auto jy = (HashUnit(cx, cy, 43) - 0.5) * 0.72 * cell;
					const auto phase = HashUnit(cx, cy, 57) * kTwoPi;
					const auto px = cx * cell + jx + std::sin(tSec * 0.9 + phase) * 8.0;
					const auto py = cy * cell + jy + std::cos(tSec * 0.8 + phase * 1.2) * 8.0;
					const auto dx = px - rx;
					const auto dy = py - ry;
					const auto dist = std::sqrt(dx * dx + dy * dy);
					if (dist > kMaxR) {
						continue;
					}
					const auto w = 1.0 - dist / kMaxR;
					nodes.push_back({ QPointF(px, py), w * w });
				}
			}

			const auto linkDist = cell * 1.45;
			const auto linkDistSq = linkDist * linkDist;
			QPen linePen;
			linePen.setWidthF(std::max(0.8, 1.1 * sizeScale));
			for (auto i = 0; i < int(nodes.size()); ++i) {
				// Link to cursor.
				const auto ca = int(std::lround(std::clamp(nodes[i].weight * _ringPresence * 0.58, 0.0, 0.75) * 255.0));
				if (ca > 4) {
					linePen.setColor(QColor(haloBase.red(), haloBase.green(), haloBase.blue(), ca));
					p.setPen(linePen);
					p.drawLine(QPointF(rx, ry), nodes[i].pos);
				}
				// Link to neighbors.
				for (auto j = i + 1; j < int(nodes.size()); ++j) {
					const auto ddx = nodes[i].pos.x() - nodes[j].pos.x();
					const auto ddy = nodes[i].pos.y() - nodes[j].pos.y();
					const auto dSq = ddx * ddx + ddy * ddy;
					if (dSq < linkDistSq) {
						const auto prox = 1.0 - std::sqrt(dSq) / linkDist;
						const auto la = int(std::lround(std::clamp(
							prox * std::min(nodes[i].weight, nodes[j].weight) * _ringPresence * 0.78,
							0.0,
							0.85) * 255.0));
						if (la > 4) {
							linePen.setColor(QColor(haloBase.red(), haloBase.green(), haloBase.blue(), la));
							p.setPen(linePen);
							p.drawLine(nodes[i].pos, nodes[j].pos);
						}
					}
				}
			}
			p.setPen(Qt::NoPen);
			for (const auto &n : nodes) {
				const auto nr = std::max(1.2, (1.6 + 2.2 * n.weight) * sizeScale);
				const auto na = int(std::lround(std::clamp(n.weight * _ringPresence * 0.95, 0.0, 0.98) * 255.0));
				p.setBrush(QColor(haloBase.red(), haloBase.green(), haloBase.blue(), na));
				p.drawEllipse(n.pos, nr, nr);
			}
			p.restore();
			return;
		}

		// Grid-based cursor effects: AntigravityHalo, OrbitalVortex, MagneticMatrix.
		const auto cell = 64.0 - densityNorm * 42.0;
		const auto maxR = (settings.cursorEffect == CursorEffect::MagneticMatrix) ? 320.0 : 590.0;

		const auto minCx = std::max(0, int(std::floor((rx - maxR) / cell)));
		const auto maxCx = std::min(int(std::ceil(_width / cell)), int(std::ceil((rx + maxR) / cell)));
		const auto minCy = std::max(0, int(std::floor((ry - maxR) / cell)));
		const auto maxCy = std::min(int(std::ceil(_height / cell)), int(std::ceil((ry + maxR) / cell)));

		p.setBrush(Qt::NoBrush);
		QPen pen;
		pen.setCapStyle(Qt::RoundCap);

		for (auto cy = minCy; cy <= maxCy; ++cy) {
			const auto rowOffset = (settings.cursorEffect == CursorEffect::MagneticMatrix)
				? 0.0
				: ((cy & 1) ? (cell * 0.5) : 0.0);
			for (auto cx = minCx; cx <= maxCx; ++cx) {
				const auto jitterScale = (settings.cursorEffect == CursorEffect::MagneticMatrix) ? 0.0 : 0.72;
				const auto jx = (HashUnit(cx, cy, 11) - 0.5) * jitterScale * cell;
				const auto jy = (HashUnit(cx, cy, 23) - 0.5) * jitterScale * cell;
				const auto px = cx * cell + rowOffset + jx;
				const auto py = cy * cell + jy;

				const auto dx = px - rx;
				const auto dy = py - ry;
				const auto distSq = dx * dx + dy * dy;
				if (distSq > maxR * maxR) {
					continue;
				}
				const auto dist = std::sqrt(distSq);

				if (settings.cursorEffect == CursorEffect::MagneticMatrix) {
					const auto norm = 1.0 - dist / maxR;
					const auto lens = norm * norm;
					const auto bulge = std::sin(norm * 3.14159265358979323846) * 14.0;
					const auto ux = (dist > 0.1) ? (dx / dist) : 0.0;
					const auto uy = (dist > 0.1) ? (dy / dist) : 0.0;
					const auto drawX = px + ux * bulge;
					const auto drawY = py + uy * bulge;
					const auto arm = (1.6 + 4.4 * lens) * sizeScale;
					const auto alpha = int(std::lround(std::clamp(lens * _ringPresence * 0.92, 0.0, 0.96) * 255.0));
					if (alpha <= 3) {
						continue;
					}
					pen.setColor(QColor(haloBase.red(), haloBase.green(), haloBase.blue(), alpha));
					pen.setWidthF(std::max(1.0, (1.1 + 1.1 * lens) * sizeScale));
					p.setPen(pen);
					p.drawLine(QPointF(drawX - arm, drawY), QPointF(drawX + arm, drawY));
					p.drawLine(QPointF(drawX, drawY - arm), QPointF(drawX, drawY + arm));
					continue;
				}

				if (distSq < 1024.0) {
					continue;
				}
				const auto ux = dx / dist;
				const auto uy = dy / dist;
				const auto angle = std::atan2(dy, dx);

				if (settings.cursorEffect == CursorEffect::OrbitalVortex) {
					const auto ringR = 210.0 + 28.0 * std::sin(tSec * 1.4 + angle * 3.0);
					const auto delta = (dist - ringR) / 170.0;
					const auto band = std::exp(-delta * delta);
					if (band < 0.06) {
						continue;
					}
					const auto swirl = tSec * 1.45 + (1.0 - dist / maxR) * 2.2;
					const auto orbX = rx + std::cos(angle + swirl * 0.35 * band) * dist;
					const auto orbY = ry + std::sin(angle + swirl * 0.35 * band) * dist;
					// Tangent direction for swirling orbital dashes.
					const auto tx = -uy;
					const auto ty = ux;
					const auto halfLen = (2.2 + 6.4 * band) * sizeScale;
					const auto penW = std::max(0.8, (1.4 + 1.4 * band) * sizeScale);
					const auto alpha = int(std::lround(std::clamp(band * _ringPresence * 0.90, 0.0, 0.95) * 255.0));
					pen.setColor(QColor(haloBase.red(), haloBase.green(), haloBase.blue(), alpha));
					pen.setWidthF(penW);
					p.setPen(pen);
					p.drawLine(
						QPointF(orbX - tx * halfLen, orbY - ty * halfLen),
						QPointF(orbX + tx * halfLen, orbY + ty * halfLen));
					continue;
				}

				// Default: CursorEffect::AntigravityHalo
				const auto ringR = 256.0
					+ 32.0 * std::sin(tSec * 1.35 + angle * 2.0)
					+ 18.0 * std::cos(tSec * 0.90 - angle * 3.0);
				const auto delta = (dist - ringR) / 176.0;
				const auto band = std::exp(-delta * delta);
				if (band < 0.06) {
					continue;
				}

				const auto ripple = std::sin(dist * 0.022 - tSec * 2.4 + angle) * 10.0 * band;
				const auto disp = 16.0 * band + ripple;
				const auto drawX = px + ux * disp;
				const auto drawY = py + uy * disp;

				const auto halfLen = (2.0 + 5.2 * band) * sizeScale;
				const auto penW = std::max(0.8, (1.6 + 1.4 * band) * sizeScale);
				const auto alpha = int(std::lround(std::clamp(band * _ringPresence * 0.90, 0.0, 0.95) * 255.0));

				pen.setColor(QColor(haloBase.red(), haloBase.green(), haloBase.blue(), alpha));
				pen.setWidthF(penW);
				p.setPen(pen);
				p.drawLine(
					QPointF(drawX - ux * halfLen, drawY - uy * halfLen),
					QPointF(drawX + ux * halfLen, drawY + uy * halfLen));
			}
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
		p.setRenderHint(QPainter::SmoothPixmapTransform, true);

		if (showLogo && g > 0.005) {
			const auto driftX = std::sin(tSec * 0.45) * 10.0;
			const auto driftY = std::cos(tSec * 0.35) * 6.0;
			const auto glowOpacity = 0.18 * g * logoOpacity;
			const auto rx = 185.0 * (double(logoPixelSize) / 46.0);
			const auto ry = 95.0 * (double(logoPixelSize) / 46.0);
			const auto &glowSprite = SpriteCache::Instance().glowSecondary(
				ResolveGlowColor(settings, IsDarkPalette(), true));
			p.setOpacity(std::clamp(glowOpacity, 0.0, 1.0));
			p.drawPixmap(
				QRectF(cx + driftX - rx, cy + driftY - ry, rx * 2.0, ry * 2.0),
				glowSprite,
				glowSprite.rect());
		}

		auto visTop = cy - visH * 0.5;
		if (showLogo) {
			const auto &logoPm = SpriteCache::Instance().logo(
				settings.logoText,
				settings.logoGlowIntensity,
				logoPixelSize,
				dpr,
				st::windowFg->c);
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
		const auto visBase = ResolveVisualizerColor(settings, IsDarkPalette());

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
			QPen pen(QColor(visBase.red(), visBase.green(), visBase.blue(), int(std::lround(255.0 * std::clamp(baseAlphaScale, 0.0, 1.0)))), 1.8);
			pen.setCapStyle(Qt::RoundCap);
			p.setPen(pen);
			p.setBrush(Qt::NoBrush);
			p.drawPath(path);
			p.restore();
			return;
		}

		auto barW = double(std::clamp(settings.audioBarWidth, 1, 6));
		auto barGap = double(std::clamp(settings.audioBarGap, 1, 8));
		const auto desiredW = kAudioBarCount * barW + (kAudioBarCount - 1) * barGap;
		if (desiredW > aw && desiredW > 1.0) {
			const auto scale = aw / desiredW;
			barW = std::max(1.0, barW * scale);
			barGap = std::max(0.5, barGap * scale);
		}
		const auto totalW = kAudioBarCount * barW + (kAudioBarCount - 1) * barGap;
		const auto startX = rect.center().x() - totalW * 0.5;
		const auto step = barW + barGap;
		const auto radius = barW * 0.5;

		p.save();
		p.setRenderHint(QPainter::Antialiasing, true);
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
			const auto x = startX + i * step;
			const auto barH = std::max(3.0, clamped * (ah - 3.0));
			const auto y = (settings.audioStyle == AudioStyle::Mirror)
				? (rect.top() + (ah - barH) * 0.5)
				: (rect.top() + ah - barH - 1.5);
			// Crisp bright thin bars using custom or theme-adapted color.
			const auto alpha = std::clamp((0.68 + clamped * 0.32) * baseAlphaScale, 0.0, 1.0);
			p.setBrush(QColor(visBase.red(), visBase.green(), visBase.blue(), int(std::lround(alpha * 255.0))));
			p.drawRoundedRect(QRectF(x, y, barW, barH), radius, radius);
		}
		p.restore();
	}

	void paintVerticalVisualizer(
			QPainter &p,
			double tSec,
			const QRectF &rect,
			const Settings &settings) const {
		if (!settings.audioEnabled || rect.width() < 20.0 || rect.height() < 48.0) {
			return;
		}
		auto barH = double(std::clamp(settings.audioBarWidth, 1, 6));
		auto barGap = double(std::clamp(settings.audioBarGap, 1, 8)) + 1.0;
		const auto maxUsableH = std::min(rect.height() - 20.0, 260.0);
		const auto desiredH = kAudioBarCount * barH + (kAudioBarCount - 1) * barGap;
		if (desiredH > maxUsableH && desiredH > 1.0) {
			const auto scale = maxUsableH / desiredH;
			barH = std::max(1.0, barH * scale);
			barGap = std::max(1.0, barGap * scale);
		}
		const auto totalH = kAudioBarCount * barH + (kAudioBarCount - 1) * barGap;
		const auto startY = rect.center().y() - totalH * 0.5;
		const auto step = barH + barGap;
		const auto cx = rect.center().x();
		const auto maxBarW = std::max(8.0, rect.width() * 0.64);
		const auto radius = barH * 0.5;

		const auto visBase = ResolveVisualizerColor(settings, IsDarkPalette());

		p.save();
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setPen(Qt::NoPen);

		for (auto i = 0; i < kAudioBarCount; ++i) {
			const auto centerIdx = (kAudioBarCount - 1) * 0.5;
			const auto distFromCenter = std::abs(double(i) - centerIdx) / centerIdx;
			const auto freqIdx = std::min(
				kAudioBarCount - 1,
				int(std::floor(distFromCenter * (kAudioBarCount - 1))));
			const auto val = std::clamp(double(_smoothSpectrum[freqIdx]), 0.0, 1.0);
			const auto idleWave = 0.06 + 0.05 * (0.5 + 0.5 * std::sin(tSec * 2.2 - distFromCenter * 4.5));
			const auto level = std::max(val, idleWave * (1.0 - distFromCenter * 0.45));

			const auto w = std::max(3.5, level * maxBarW);
			const auto y = startY + i * step;
			const auto alpha = _audioActive || !_audioSettled
				? std::clamp(0.32 + val * 0.68, 0.0, 1.0)
				: std::clamp(0.18 + (1.0 - distFromCenter) * 0.16, 0.0, 0.4);
			p.setBrush(QColor(visBase.red(), visBase.green(), visBase.blue(), int(std::lround(alpha * 255.0))));
			p.drawRoundedRect(QRectF(cx - w * 0.5, y, w, barH), radius, radius);
		}
		p.restore();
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
	struct TrailPoint {
		QPointF pos;
		double tSec = 0.;
	};
	QPointF _ringPos;
	bool _ringInitialized = false;
	double _ringPresence = 0.0;
	std::deque<TrailPoint> _trail;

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
				entry.state->promoteKind(kind);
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
			if (!isActiveWin && (_tickCount % 15) != 0) {
				continue;
			}

			const auto kind = entry.state->kind();
			if (kind == SceneState::Kind::Player) {
				entry.state->advance(dt, tSec, settings, std::nullopt);
				if (entry.state->shouldAnimatePlayer(settings)
					|| (settings.enabled && settings.uiGlowEnabled)) {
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
					w->update();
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
			if ((settings.mouseInteract || settings.cursorEffect != CursorEffect::None) && isActiveWin) {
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
	quint64 _tickCount = 0;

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
	const auto isDark = IsDarkPalette();
	p.fillRect(clip, st::windowBg->c);
	const auto tSec = mgr.elapsedSeconds();
	const auto *win = widget->window();
	const auto winOffset = win ? QPointF(widget->mapTo(win, QPoint(0, 0))) : QPointF();
	const auto winSize = win ? win->size() : fillSize;
	state.paintGlows(p, tSec, settings, 1.0, 0.0, winOffset, winSize);
	state.paintParticles(p, settings);
	state.paintAntigravityField(p, tSec, settings);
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
	const auto *win = widget->window();
	const auto winOffset = win ? QPointF(widget->mapTo(win, QPoint(0, 0))) : QPointF();
	const auto winSize = win ? win->size() : QSize(widget->width(), vh);
	p.save();
	p.setClipRect(clip);
	if (settings.uiGlowEnabled) {
		state.paintGlows(p, mgr.elapsedSeconds(), settings, 0.52, yOffset, winOffset, winSize);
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
	auto &state = mgr.stateFor(widget, SceneState::Kind::Panel);
	const auto tSec = mgr.elapsedSeconds();
	const auto strength = std::max(0.25, settings.bgGlowIntensity / 100.0);

	const auto *win = widget->window();
	const auto winOffset = win ? QPointF(widget->mapTo(win, QPoint(0, 0))) : QPointF();
	const auto winSize = win ? win->size() : area.size();

	const auto isDark = IsDarkPalette();
	const auto specBase = ResolveSpecColor(settings, isDark);
	p.save();
	p.setClipRect(area);
	// Unified window-space ambient glow so adjacent panels flow seamlessly.
	state.paintGlows(p, tSec, settings, isDark ? 0.56 : 0.85, 0.0, winOffset, winSize);

	// Unified window-space diagonal specular sheen ("spec") gliding across the whole client.
	if (winSize.width() > 0 && winSize.height() > 0) {
		const auto phase = 0.5 + 0.5 * std::sin(tSec * 0.28);
		const auto specCenter = 0.12 + 0.76 * phase;
		QLinearGradient specGrad(
			QPointF(-winOffset.x(), -winOffset.y()),
			QPointF(winSize.width() - winOffset.x(), winSize.height() - winOffset.y()));
		const auto peakAlpha = int(std::lround(std::clamp((isDark ? 18.0 : 44.0) * strength, 0.0, 56.0)));
		specGrad.setColorAt(0.0, QColor(specBase.red(), specBase.green(), specBase.blue(), 0));
		specGrad.setColorAt(std::clamp(specCenter - 0.14, 0.01, 0.97), QColor(specBase.red(), specBase.green(), specBase.blue(), 0));
		specGrad.setColorAt(std::clamp(specCenter, 0.02, 0.98), QColor(specBase.red(), specBase.green(), specBase.blue(), peakAlpha));
		specGrad.setColorAt(std::clamp(specCenter + 0.14, 0.03, 0.99), QColor(specBase.red(), specBase.green(), specBase.blue(), 0));
		specGrad.setColorAt(1.0, QColor(specBase.red(), specBase.green(), specBase.blue(), 0));
		p.setOpacity(1.0);
		p.fillRect(area, specGrad);
	}

	if (edge == PanelGlowEdge::Bottom || edge == PanelGlowEdge::Top) {
		const auto y = (edge == PanelGlowEdge::Bottom)
			? (area.bottom() - 0.5)
			: (area.top() + 0.5);
		const auto center = 0.5 + 0.28 * std::sin(tSec * 0.55);
		QLinearGradient lineGrad(area.left(), y, area.right(), y);
		lineGrad.setColorAt(0.0, QColor(255, 255, 255, 0));
		lineGrad.setColorAt(std::clamp(center - 0.24, 0.01, 0.98), QColor(225, 235, 255, 16));
		lineGrad.setColorAt(std::clamp(center, 0.02, 0.99), QColor(255, 255, 255, int(std::lround(48.0 * strength))));
		lineGrad.setColorAt(std::clamp(center + 0.24, 0.02, 0.99), QColor(225, 235, 255, 16));
		lineGrad.setColorAt(1.0, QColor(255, 255, 255, 0));
		p.setOpacity(1.0);
		p.setPen(QPen(QBrush(lineGrad), 1.0));
		p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
	} else if (edge == PanelGlowEdge::Right || edge == PanelGlowEdge::Left) {
		const auto x = (edge == PanelGlowEdge::Right)
			? (area.right() - 0.5)
			: (area.left() + 0.5);
		const auto center = 0.5 + 0.28 * std::sin(tSec * 0.45);
		QLinearGradient lineGrad(x, area.top(), x, area.bottom());
		lineGrad.setColorAt(0.0, QColor(255, 255, 255, 0));
		lineGrad.setColorAt(std::clamp(center - 0.24, 0.01, 0.98), QColor(225, 235, 255, 16));
		lineGrad.setColorAt(std::clamp(center, 0.02, 0.99), QColor(255, 255, 255, int(std::lround(44.0 * strength))));
		lineGrad.setColorAt(std::clamp(center + 0.24, 0.02, 0.99), QColor(225, 235, 255, 16));
		lineGrad.setColorAt(1.0, QColor(255, 255, 255, 0));
		p.setOpacity(1.0);
		p.setPen(QPen(QBrush(lineGrad), 1.0));
		p.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
	}

	p.restore();
}

void PaintRoundedGlassCard(
		not_null<QWidget*> widget,
		QPainter &p,
		QRect area,
		int radius) {
	const auto settings = CurrentSettings();
	if (!settings.enabled || !settings.uiGlowEnabled || area.width() < 16 || area.height() < 16) {
		return;
	}
	auto &mgr = HostManager::Instance();
	auto &state = mgr.stateFor(widget, SceneState::Kind::Panel);
	const auto tSec = mgr.elapsedSeconds();
	const auto strength = std::max(0.25, settings.bgGlowIntensity / 100.0);

	const auto *win = widget->window();
	const auto winOffset = win ? QPointF(widget->mapTo(win, QPoint(0, 0))) : QPointF();
	const auto winSize = win ? win->size() : area.size();

	QPainterPath clipPath;
	const auto rectF = QRectF(area).adjusted(0.5, 0.5, -0.5, -0.5);
	clipPath.addRoundedRect(rectF, radius, radius);

	const auto isDark = IsDarkPalette();
	const auto specBase = ResolveSpecColor(settings, isDark);

	p.save();
	p.setRenderHint(QPainter::Antialiasing, true);
	p.setClipPath(clipPath);
	auto cardBg = isDark
		? (st::windowBg->c.lightness() > 10 ? QColor(28, 31, 38, 220) : QColor(8, 10, 14, 210))
		: QColor(242, 246, 253, 225);
	p.fillRect(area, cardBg);
	state.paintGlows(p, tSec, settings, isDark ? 0.65 : 0.90, 0.0, winOffset, winSize);

	if (winSize.width() > 0 && winSize.height() > 0) {
		const auto phase = 0.5 + 0.5 * std::sin(tSec * 0.28);
		const auto specCenter = 0.12 + 0.76 * phase;
		QLinearGradient specGrad(
			QPointF(-winOffset.x(), -winOffset.y()),
			QPointF(winSize.width() - winOffset.x(), winSize.height() - winOffset.y()));
		const auto peakAlpha = int(std::lround(std::clamp((isDark ? 22.0 : 32.0) * strength, 0.0, 40.0)));
		specGrad.setColorAt(0.0, QColor(specBase.red(), specBase.green(), specBase.blue(), 0));
		specGrad.setColorAt(std::clamp(specCenter - 0.14, 0.01, 0.97), QColor(specBase.red(), specBase.green(), specBase.blue(), 0));
		specGrad.setColorAt(std::clamp(specCenter, 0.02, 0.98), QColor(specBase.red(), specBase.green(), specBase.blue(), peakAlpha));
		specGrad.setColorAt(std::clamp(specCenter + 0.14, 0.03, 0.99), QColor(specBase.red(), specBase.green(), specBase.blue(), 0));
		specGrad.setColorAt(1.0, QColor(specBase.red(), specBase.green(), specBase.blue(), 0));
		p.setOpacity(1.0);
		p.fillRect(area, specGrad);
	}
	p.restore();

	// Soft animated specular border around the rounded glass card.
	p.save();
	p.setRenderHint(QPainter::Antialiasing, true);
	const auto borderPhase = 0.5 + 0.5 * std::sin(tSec * 0.45);
	QLinearGradient borderGrad(rectF.topLeft(), rectF.bottomRight());
	borderGrad.setColorAt(0.0, QColor(specBase.red(), specBase.green(), specBase.blue(), int(std::lround((16.0 + 20.0 * borderPhase) * strength))));
	borderGrad.setColorAt(0.5, QColor(specBase.red(), specBase.green(), specBase.blue(), int(std::lround(12.0 * strength))));
	borderGrad.setColorAt(1.0, QColor(specBase.red(), specBase.green(), specBase.blue(), int(std::lround((16.0 + 20.0 * (1.0 - borderPhase)) * strength))));
	p.setPen(QPen(QBrush(borderGrad), 1.0));
	p.setBrush(Qt::NoBrush);
	p.drawPath(clipPath);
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

void PaintVerticalVisualizer(
		not_null<QWidget*> widget,
		QPainter &p,
		QRect area) {
	const auto settings = CurrentSettings();
	if (!settings.enabled || !settings.audioEnabled || area.height() < 56) {
		return;
	}
	auto &mgr = HostManager::Instance();
	auto &state = mgr.stateFor(widget, SceneState::Kind::Player);

	p.save();
	p.setClipRect(area);
	state.paintVerticalVisualizer(p, mgr.elapsedSeconds(), QRectF(area), settings);
	p.restore();
}

} // namespace Senta
