/*
This file is part of Aether, a Telegram Desktop fork.
*/
#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>

#include <atomic>
#include <mutex>
#include <thread>

namespace Senta {

class DpiProxyManager final {
public:
	static constexpr int kDefaultPort = 10808;
	static constexpr int kPresetBasic = 0;
	static constexpr int kPresetMobile = 1;
	static constexpr int kPresetWired = 2;
	static constexpr int kPresetAggressive = 3;
	static constexpr int kPresetCustom = 4;

	static DpiProxyManager &Instance();

	[[nodiscard]] static QStringList PresetTitles(bool ru);
	[[nodiscard]] static QString PresetTitle(int preset, bool ru);
	[[nodiscard]] static QString ArgsForPreset(
		int preset,
		const QString &customArgs);

	void startIfEnabled();
	void start();
	void stop();
	void shutdown();
	void restart();

	[[nodiscard]] bool isRunning() const;
	[[nodiscard]] int activePort() const;

private:
	DpiProxyManager() = default;
	~DpiProxyManager();

	void stopNativeLocked();
	void activateTelegramProxy(int port);
	void disableTelegramProxyIfLocal(int portSnapshot);

	mutable std::mutex _mutex;
	std::thread _worker;
	std::atomic<int> _activePort{ 0 };
	int _registeredPort = 0;
};

} // namespace Senta
