/*
This file is part of Aether, a Telegram Desktop fork.
*/
#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>

#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

namespace Senta {

class TgWsBridge;

class DpiProxyManager final {
public:
	static constexpr int kDefaultPort = 10808;
	static constexpr int kPresetBasic = 0;      // TG-WS Auto (WSS + auto ByeDPI TLS fallback)
	static constexpr int kPresetMobile = 1;     // TG-WS + ByeDPI TLS (Rostelecom / Mobile)
	static constexpr int kPresetWired = 2;      // ByeDPI TCP (Wired ISP)
	static constexpr int kPresetAggressive = 3; // ByeDPI TCP (Aggressive)
	static constexpr int kPresetCustom = 4;     // Custom ciadpi args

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
	DpiProxyManager();
	~DpiProxyManager();

	bool startNativeLocked(int port, const QString &rawArgs);
	void stopAllLocked();
	void activateTelegramProxy(int port);
	void disableTelegramProxyIfLocal(int portSnapshot);

	mutable std::mutex _mutex;
	std::thread _worker;
	std::unique_ptr<TgWsBridge> _wsBridge;
	std::atomic<int> _activePort{ 0 };
	int _registeredPort = 0;
};

} // namespace Senta
