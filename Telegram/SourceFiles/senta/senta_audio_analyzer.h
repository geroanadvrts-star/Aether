/*
This file is part of Herogram, a Telegram Desktop fork.
*/
#pragma once

#include <array>
#include <mutex>
#include <vector>

namespace Senta {

inline constexpr auto kAudioBarCount = 34;

class AudioAnalyzer final {
public:
	static AudioAnalyzer &Instance();

	void pushPlaybackWindow(
		std::vector<float> &&monoSamples,
		int sampleRate,
		float64 speed,
		float64 gain);
	void setIdle();

	void sampleSpectrum(
		float sensitivity,
		std::array<float, kAudioBarCount> &out,
		bool &active) const;

private:
	AudioAnalyzer() = default;

	mutable std::mutex _mutex;
	std::vector<float> _window;
	int _sampleRate = 48000;
	float64 _speed = 1.;
	float64 _gain = 1.;
	crl::time _capturedAt = 0;
	bool _playing = false;

};

} // namespace Senta
