/*
This file is part of Herogram, a Telegram Desktop fork.
*/
#include "senta/senta_audio_analyzer.h"

#include <cmath>
#include <complex>

namespace Senta {
namespace {

constexpr auto kFftSize = 512;
constexpr auto kTwoPiF = 2.0f * 3.14159265358979323846f;

void ComputeFft(std::array<std::complex<float>, kFftSize> &data) {
	// Bit-reversal permutation.
	for (auto i = 1, j = 0; i < kFftSize; ++i) {
		auto bit = kFftSize >> 1;
		for (; j & bit; bit >>= 1) {
			j ^= bit;
		}
		j ^= bit;
		if (i < j) {
			std::swap(data[i], data[j]);
		}
	}

	// Iterative Cooley-Tukey radix-2 FFT.
	for (auto len = 2; len <= kFftSize; len <<= 1) {
		const auto angle = -kTwoPiF / float(len);
		const auto wlen = std::complex<float>(std::cos(angle), std::sin(angle));
		for (auto i = 0; i < kFftSize; i += len) {
			auto w = std::complex<float>(1.f, 0.f);
			const auto half = len >> 1;
			for (auto j = 0; j < half; ++j) {
				const auto u = data[i + j];
				const auto v = data[i + j + half] * w;
				data[i + j] = u + v;
				data[i + j + half] = u - v;
				w *= wlen;
			}
		}
	}
}

} // namespace

AudioAnalyzer &AudioAnalyzer::Instance() {
	static AudioAnalyzer instance;
	return instance;
}

void AudioAnalyzer::pushPlaybackWindow(
		std::vector<float> &&monoSamples,
		int sampleRate,
		float64 speed,
		float64 gain) {
	std::scoped_lock lock(_mutex);
	_window = std::move(monoSamples);
	_sampleRate = (sampleRate > 0) ? sampleRate : 48000;
	_speed = (speed > 0.1) ? speed : 1.;
	_gain = std::clamp(gain, 0.05, 1.5);
	_capturedAt = crl::now();
	_playing = !_window.empty();
}

void AudioAnalyzer::setIdle() {
	std::scoped_lock lock(_mutex);
	_playing = false;
	_window.clear();
}

void AudioAnalyzer::sampleSpectrum(
		float sensitivity,
		std::array<float, kAudioBarCount> &out,
		bool &active) const {
	out.fill(0.f);
	active = false;

	std::array<std::complex<float>, kFftSize> fftData{};
	float gain = 1.f;
	{
		std::scoped_lock lock(_mutex);
		const auto now = crl::now();
		const auto elapsedMs = std::max<crl::time>(0, now - _capturedAt);
		if (!_playing || _window.empty() || elapsedMs > 450) {
			return;
		}
		active = true;
		gain = float(_gain);

		const auto offset = int(std::llround(
			(elapsedMs / 1000.0) * _sampleRate * _speed));
		const auto total = int(_window.size());
		const auto start = std::clamp(
			offset,
			0,
			std::max(0, total - kFftSize));

		for (auto i = 0; i < kFftSize; ++i) {
			const auto idx = start + i;
			const auto s = (idx < total) ? _window[idx] : 0.f;
			const auto hann = 0.5f * (1.f - std::cos(
				kTwoPiF * float(i) / float(kFftSize - 1)));
			fftData[i] = std::complex<float>(s * hann, 0.f);
		}
	}

	ComputeFft(fftData);

	const auto half = kFftSize / 2;
	const auto maxBin = std::max(kAudioBarCount, int(half * 0.72f));
	const auto sens = std::max(0.1f, sensitivity) * gain;

	for (auto i = 0; i < kAudioBarCount; ++i) {
		const auto t0 = float(i) / float(kAudioBarCount);
		const auto t1 = float(i + 1) / float(kAudioBarCount);
		auto b0 = std::clamp(
			1 + int(std::floor(std::pow(t0, 1.35f) * (maxBin - 1))),
			1,
			half - 1);
		auto b1 = std::clamp(
			1 + int(std::floor(std::pow(t1, 1.35f) * (maxBin - 1))),
			b0 + 1,
			half);

		auto peak = 0.f;
		for (auto b = b0; b < b1; ++b) {
			const auto mag = std::abs(fftData[b]) / float(kFftSize * 0.25f);
			if (mag > peak) {
				peak = mag;
			}
		}
		const auto raw = std::max(0.f, peak * sens);
		out[i] = std::min(1.f, std::pow(raw * 3.0f, 0.56f));
	}
}

} // namespace Senta
