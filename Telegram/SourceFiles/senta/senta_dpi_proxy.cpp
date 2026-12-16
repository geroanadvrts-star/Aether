/*
This file is part of Aether, a Telegram Desktop fork.
*/
#include "senta/senta_dpi_proxy.h"

#include "core/application.h"
#include "core/core_settings.h"
#include "core/core_settings_proxy.h"
#include "mtproto/mtproto_proxy_data.h"
#include "senta/byedpi/proxy.h"
#include "senta/senta_settings.h"

#include <QtNetwork/QHostAddress>
#include <QtNetwork/QTcpServer>
#include <QtNetwork/QTcpSocket>

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

namespace Senta {
namespace {

constexpr auto kLocalHost = "127.0.0.1";

const char *const kPresetArgs[] = {
	"-T 3 --disorder 1 --auto=torst --oob 1 --auto=torst --split 1 --disorder 3 --auto=torst --fake -1 --ttl 8 --split 2",
	"-T 3 --oob 1 --auto=torst --split 1 --oob 3 --auto=torst --disorder 2 --auto=torst --fake -1 --ttl 6 --disorder 1",
	"-T 3 --disorder 1 --split 3 --tlsrec 1+s --auto=torst --oob 1 --tlsrec 1+s --auto=torst --fake -1 --ttl 8 --split 1",
	"-T 3 --fake -1 --ttl 8 --disorder 1 --auto=torst --oob 1 --disorder 3 --auto=torst --split 1 --split 3 --disorder 5",
};

bool IsPortFree(int port) {
	QTcpServer probe;
	if (!probe.listen(QHostAddress::LocalHost, quint16(port))) {
		return false;
	}
	probe.close();
	return true;
}

int FindAvailablePort(int preferredPort) {
	if (IsPortFree(preferredPort)) {
		return preferredPort;
	}
	for (int p = preferredPort + 1; p <= preferredPort + 50; ++p) {
		if (IsPortFree(p)) {
			return p;
		}
	}
	QTcpServer ephemeral;
	if (ephemeral.listen(QHostAddress::LocalHost, 0)) {
		const auto port = int(ephemeral.serverPort());
		ephemeral.close();
		return port;
	}
	return 0;
}

std::vector<std::string> TokenizeArgs(const QString &raw) {
	std::vector<std::string> out;
	QString cur;
	QChar quote;
	for (const auto ch : raw) {
		if (!quote.isNull()) {
			if (ch == quote) {
				quote = QChar();
			} else {
				cur.append(ch);
			}
		} else if (ch == QChar('"') || ch == QChar('\'')) {
			quote = ch;
		} else if (ch.isSpace()) {
			if (!cur.isEmpty()) {
				out.push_back(cur.toUtf8().toStdString());
				cur.clear();
			}
		} else {
			cur.append(ch);
		}
	}
	if (!cur.isEmpty()) {
		out.push_back(cur.toUtf8().toStdString());
	}
	return out;
}

std::vector<std::string> BuildArgv(int port, const QString &rawArgs) {
	std::vector<std::string> args;
	args.emplace_back("ciadpi");
	args.emplace_back("-i");
	args.emplace_back(kLocalHost);
	args.emplace_back("-p");
	args.push_back(std::to_string(port));

	const auto tokens = TokenizeArgs(rawArgs);
	for (size_t i = 0; i < tokens.size(); ++i) {
		const auto &tok = tokens[i];
		if (tok == "-i" || tok == "--ip" || tok == "-p" || tok == "--port") {
			++i;
			continue;
		}
		if (tok.rfind("--ip=", 0) == 0
			|| tok.rfind("--port=", 0) == 0
			|| tok.rfind("-i=", 0) == 0
			|| tok.rfind("-p=", 0) == 0) {
			continue;
		}
		args.push_back(tok);
	}
	return args;
}

bool WaitForSocketReady(int port, int timeoutMs) {
	const auto deadline = std::chrono::steady_clock::now()
		+ std::chrono::milliseconds(timeoutMs);
	while (std::chrono::steady_clock::now() < deadline) {
		if (is_byedpi_proxy_running()) {
			QTcpSocket probe;
			probe.connectToHost(QHostAddress::LocalHost, quint16(port));
			if (probe.waitForConnected(150)) {
				probe.disconnectFromHost();
				return true;
			}
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(30));
	}
	return is_byedpi_proxy_running() != 0;
}

MTP::ProxyData MakeLocalSocks5Proxy(int port) {
	MTP::ProxyData proxy;
	proxy.type = MTP::ProxyData::Type::Socks5;
	proxy.host = QString::fromLatin1(kLocalHost);
	proxy.port = uint32(port);
	return proxy;
}

} // namespace

DpiProxyManager &DpiProxyManager::Instance() {
	static DpiProxyManager manager;
	return manager;
}

DpiProxyManager::~DpiProxyManager() {
	std::lock_guard<std::mutex> lock(_mutex);
	stopNativeLocked();
}

QStringList DpiProxyManager::PresetTitles(bool ru) {
	if (ru) {
		return {
			u"Базовый"_q,
			u"Мобильные операторы"_q,
			u"Проводной интернет"_q,
			u"Агрессивный"_q,
			u"Свой пресет"_q,
		};
	}
	return {
		u"Basic"_q,
		u"Mobile carriers"_q,
		u"Wired ISP"_q,
		u"Aggressive"_q,
		u"Custom preset"_q,
	};
}

QString DpiProxyManager::PresetTitle(int preset, bool ru) {
	const auto titles = PresetTitles(ru);
	const auto idx = std::clamp(preset, 0, int(titles.size()) - 1);
	return titles[idx];
}

QString DpiProxyManager::ArgsForPreset(
		int preset,
		const QString &customArgs) {
	if (preset >= 0 && preset < 4) {
		return QString::fromLatin1(kPresetArgs[preset]);
	}
	const auto trimmed = customArgs.trimmed();
	return trimmed.isEmpty()
		? QString::fromLatin1(kDefaultDpiBypassArgs)
		: trimmed;
}

bool DpiProxyManager::isRunning() const {
	return (is_byedpi_proxy_running() != 0) && (_activePort.load() > 0);
}

int DpiProxyManager::activePort() const {
	return _activePort.load();
}

void DpiProxyManager::startIfEnabled() {
	if (CurrentSettings().enableDpiBypass) {
		start();
	}
}

void DpiProxyManager::start() {
	int startedPort = 0;
	{
		std::lock_guard<std::mutex> lock(_mutex);
		if (isRunning()) {
			startedPort = _activePort.load();
		} else {
			stopNativeLocked();
			const auto s = CurrentSettings();
			const auto port = FindAvailablePort(kDefaultPort);
			if (port <= 0) {
				return;
			}
			const auto rawArgs = ArgsForPreset(
				s.dpiBypassPreset,
				s.dpiBypassCustomArgs);
			auto argvStrings = BuildArgv(port, rawArgs);
			_activePort.store(port);
			_worker = std::thread([args = std::move(argvStrings)]() mutable {
				std::vector<char*> argv;
				argv.reserve(args.size() + 1);
				for (auto &a : args) {
					argv.push_back(a.data());
				}
				argv.push_back(nullptr);
				start_byedpi_proxy(int(args.size()), argv.data());
			});

			if (WaitForSocketReady(port, 1500)) {
				startedPort = port;
			} else {
				stopNativeLocked();
				_activePort.store(0);
			}
		}
	}
	if (startedPort > 0) {
		activateTelegramProxy(startedPort);
	}
}

void DpiProxyManager::stop() {
	int portSnapshot = 0;
	{
		std::lock_guard<std::mutex> lock(_mutex);
		portSnapshot = _activePort.exchange(0);
		stopNativeLocked();
	}
	disableTelegramProxyIfLocal(portSnapshot);
}

void DpiProxyManager::shutdown() {
	std::lock_guard<std::mutex> lock(_mutex);
	_activePort.store(0);
	stopNativeLocked();
}

void DpiProxyManager::restart() {
	{
		std::lock_guard<std::mutex> lock(_mutex);
		stopNativeLocked();
		_activePort.store(0);
	}
	if (CurrentSettings().enableDpiBypass) {
		start();
	} else {
		disableTelegramProxyIfLocal(0);
	}
}

void DpiProxyManager::stopNativeLocked() {
	stop_byedpi_proxy();
	if (_worker.joinable()) {
		_worker.join();
	}
}

void DpiProxyManager::activateTelegramProxy(int port) {
	crl::on_main([this, port] {
		if (!Core::IsAppLaunched()) {
			return;
		}
		auto &proxySettings = Core::App().settings().proxy();
		const auto proxy = MakeLocalSocks5Proxy(port);

		if (_registeredPort > 0 && _registeredPort != port) {
			const auto oldProxy = MakeLocalSocks5Proxy(_registeredPort);
			proxySettings.removeFromList(oldProxy);
		}
		if (proxySettings.indexInList(proxy) < 0) {
			proxySettings.insertToList(0, proxy);
		}
		_registeredPort = port;

		Core::App().setCurrentProxy(
			proxy,
			MTP::ProxyData::Settings::Enabled);
		Core::App().saveSettingsDelayed();
	});
}

void DpiProxyManager::disableTelegramProxyIfLocal(int portSnapshot) {
	crl::on_main([this, portSnapshot] {
		if (!Core::IsAppLaunched()) {
			return;
		}
		const auto &proxySettings = Core::App().settings().proxy();
		const auto cur = proxySettings.selected();
		const auto isLocal = (cur.type == MTP::ProxyData::Type::Socks5)
			&& (cur.host == QString::fromLatin1(kLocalHost))
			&& ((portSnapshot > 0 && int(cur.port) == portSnapshot)
				|| (_registeredPort > 0 && int(cur.port) == _registeredPort)
				|| (int(cur.port) == kDefaultPort));
		if (!isLocal) {
			return;
		}
		Core::App().setCurrentProxy(
			cur,
			MTP::ProxyData::Settings::Disabled);
		Core::App().saveSettingsDelayed();
	});
}

} // namespace Senta
