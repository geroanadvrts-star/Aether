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

#include <openssl/rand.h>
#include <openssl/ssl.h>

#ifdef Q_OS_WIN
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstring>
#include <string>
#include <vector>

namespace Senta {
namespace {

constexpr auto kLocalHost = "127.0.0.1";
constexpr auto kTgWsByeDpiTlsArgs =
	"-T 3 --tlsrec 1+s --oob 1 --auto=torst --tlsrec 1+s --disorder 1 --auto=torst --fake -1 --ttl 8 --tlsrec 1+s";

const char *const kPresetArgs[] = {
	kTgWsByeDpiTlsArgs,
	kTgWsByeDpiTlsArgs,
	"-T 3 --disorder 1 --split 3 --tlsrec 1+s --auto=torst --oob 1 --tlsrec 1+s --auto=torst --fake -1 --ttl 8 --split 1",
	"-T 3 --fake -1 --ttl 8 --disorder 1 --auto=torst --oob 1 --disorder 3 --auto=torst --split 1 --split 3 --disorder 5",
};

#ifdef Q_OS_WIN
using NativeSocket = SOCKET;
constexpr NativeSocket kInvalidSocket = INVALID_SOCKET;
inline void CloseNativeSocket(NativeSocket s) {
	if (s != INVALID_SOCKET) {
		closesocket(s);
	}
}
inline void ShutdownNativeSocket(NativeSocket s) {
	if (s != INVALID_SOCKET) {
		shutdown(s, SD_BOTH);
	}
}
#else
using NativeSocket = int;
constexpr NativeSocket kInvalidSocket = -1;
inline void CloseNativeSocket(NativeSocket s) {
	if (s >= 0) {
		close(s);
	}
}
inline void ShutdownNativeSocket(NativeSocket s) {
	if (s >= 0) {
		shutdown(s, SHUT_RDWR);
	}
}
#endif

bool SetSocketTimeoutMs(NativeSocket s, int timeoutMs) {
#ifdef Q_OS_WIN
	DWORD tv = DWORD(timeoutMs);
	setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&tv), sizeof(tv));
	setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&tv), sizeof(tv));
#else
	struct timeval tv;
	tv.tv_sec = timeoutMs / 1000;
	tv.tv_usec = (timeoutMs % 1000) * 1000;
	setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
	setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
	return true;
}

bool RecvExact(NativeSocket s, uint8_t *buf, size_t len) {
	size_t got = 0;
	while (got < len) {
		const auto n = recv(s, reinterpret_cast<char*>(buf + got), int(len - got), 0);
		if (n <= 0) {
			return false;
		}
		got += size_t(n);
	}
	return true;
}

bool SendAll(NativeSocket s, const uint8_t *buf, size_t len) {
	size_t sent = 0;
	while (sent < len) {
		const auto n = send(s, reinterpret_cast<const char*>(buf + sent), int(len - sent), 0);
		if (n <= 0) {
			return false;
		}
		sent += size_t(n);
	}
	return true;
}

bool SslReadExact(SSL *ssl, uint8_t *buf, size_t len) {
	size_t got = 0;
	while (got < len) {
		const auto n = SSL_read(ssl, buf + got, int(len - got));
		if (n <= 0) {
			return false;
		}
		got += size_t(n);
	}
	return true;
}

bool SslWriteAll(SSL *ssl, const uint8_t *buf, size_t len) {
	size_t sent = 0;
	while (sent < len) {
		const auto n = SSL_write(ssl, buf + sent, int(len - sent));
		if (n <= 0) {
			return false;
		}
		sent += size_t(n);
	}
	return true;
}

bool WriteWsFrame(SSL *ssl, uint8_t opcode, const uint8_t *data, size_t len) {
	uint8_t mask[4] = {};
	RAND_bytes(mask, 4);

	std::vector<uint8_t> frame;
	frame.reserve(14 + len);
	frame.push_back(uint8_t(0x80 | (opcode & 0x0F)));
	if (len < 126) {
		frame.push_back(uint8_t(0x80 | len));
	} else if (len < 65536) {
		frame.push_back(uint8_t(0x80 | 126));
		frame.push_back(uint8_t((len >> 8) & 0xFF));
		frame.push_back(uint8_t(len & 0xFF));
	} else {
		frame.push_back(uint8_t(0x80 | 127));
		for (int i = 7; i >= 0; --i) {
			frame.push_back(uint8_t((uint64_t(len) >> (i * 8)) & 0xFF));
		}
	}
	frame.insert(frame.end(), mask, mask + 4);
	for (size_t i = 0; i < len; ++i) {
		frame.push_back(uint8_t(data[i] ^ mask[i & 3]));
	}
	return SslWriteAll(ssl, frame.data(), frame.size());
}

void SendSocks5Reply(NativeSocket s, uint8_t code) {
	const uint8_t rep[10] = { 0x05, code, 0x00, 0x01, 0, 0, 0, 0, 0, 0 };
	SendAll(s, rep, sizeof(rep));
}

NativeSocket ConnectTcp(const std::string &host, int port, int timeoutMs) {
	struct addrinfo hints = {};
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_family = AF_UNSPEC;
	struct addrinfo *res = nullptr;
	const auto portStr = std::to_string(port);
	if (getaddrinfo(host.c_str(), portStr.c_str(), &hints, &res) != 0 || !res) {
		return kInvalidSocket;
	}
	NativeSocket sock = kInvalidSocket;
	for (auto *ai = res; ai != nullptr; ai = ai->ai_next) {
		NativeSocket cand = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
		if (cand == kInvalidSocket) {
			continue;
		}
		int one = 1;
		setsockopt(cand, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&one), sizeof(one));
		SetSocketTimeoutMs(cand, timeoutMs);
		if (connect(cand, ai->ai_addr, int(ai->ai_addrlen)) == 0) {
			sock = cand;
			break;
		}
		CloseNativeSocket(cand);
	}
	freeaddrinfo(res);
	return sock;
}

NativeSocket ConnectViaLocalSocks5(int proxyPort, const std::string &dstHost, int dstPort, int timeoutMs) {
	NativeSocket s = ConnectTcp(kLocalHost, proxyPort, timeoutMs);
	if (s == kInvalidSocket) {
		return kInvalidSocket;
	}
	const uint8_t greet[3] = { 0x05, 0x01, 0x00 };
	uint8_t authRep[2] = {};
	if (!SendAll(s, greet, sizeof(greet)) || !RecvExact(s, authRep, 2) || authRep[0] != 0x05 || authRep[1] != 0x00) {
		CloseNativeSocket(s);
		return kInvalidSocket;
	}

	std::vector<uint8_t> req;
	req.reserve(7 + dstHost.size());
	req.push_back(0x05);
	req.push_back(0x01);
	req.push_back(0x00);
	req.push_back(0x03);
	req.push_back(uint8_t(dstHost.size() & 0xFF));
	req.insert(req.end(), dstHost.begin(), dstHost.end());
	req.push_back(uint8_t((dstPort >> 8) & 0xFF));
	req.push_back(uint8_t(dstPort & 0xFF));

	uint8_t rep[4] = {};
	if (!SendAll(s, req.data(), req.size()) || !RecvExact(s, rep, 4) || rep[0] != 0x05 || rep[1] != 0x00) {
		CloseNativeSocket(s);
		return kInvalidSocket;
	}
	size_t skipLen = 0;
	if (rep[3] == 0x01) {
		skipLen = 6;
	} else if (rep[3] == 0x04) {
		skipLen = 18;
	} else if (rep[3] == 0x03) {
		uint8_t dlen = 0;
		if (!RecvExact(s, &dlen, 1)) {
			CloseNativeSocket(s);
			return kInvalidSocket;
		}
		skipLen = size_t(dlen) + 2;
	} else {
		CloseNativeSocket(s);
		return kInvalidSocket;
	}
	std::vector<uint8_t> discard(skipLen);
	if (!RecvExact(s, discard.data(), skipLen)) {
		CloseNativeSocket(s);
		return kInvalidSocket;
	}
	return s;
}

int ResolveTelegramDc(const std::vector<uint8_t> &rawIp, const std::string &host) {
	if (rawIp.size() == 4) {
		const int a = rawIp[0], b = rawIp[1], c = rawIp[2], d = rawIp[3];
		if (a == 149 && b == 154) {
			if (c == 175) return (d >= 90 && d <= 140) ? 3 : 1;
			if (c == 167) {
				if (d >= 80 && d <= 120) return 4;
				if (d >= 200) return 4;
				return 2;
			}
			if (c >= 164 && c <= 166) return 2;
			if (c >= 168 && c <= 171) return (c == 171) ? 5 : 4;
			if (c >= 172 && c <= 174) return 3;
		} else if (a == 91 && b == 108) {
			if (c == 56) return 5;
			if (c == 4 || c == 5) return 4;
			return 2;
		} else if (a == 95 && b == 161 && c == 76) {
			return 2;
		}
		return 0;
	}
	auto low = host;
	std::transform(low.begin(), low.end(), low.begin(), [](unsigned char ch) {
		return char(std::tolower(ch));
	});
	if (low.rfind("2001:b28:f23d:f001:", 0) == 0) return 1;
	if (low.rfind("2001:67c:4e8:f002:", 0) == 0) return 2;
	if (low.rfind("2001:b28:f23d:f003:", 0) == 0) return 3;
	if (low.rfind("2001:67c:4e8:f004:", 0) == 0) return 4;
	if (low.rfind("2001:b28:f23f:f005:", 0) == 0) return 5;
	if (low.rfind("2001:b28:f23c:", 0) == 0) return 2;
	return 0;
}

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

class TgWsBridge final {
public:
	static constexpr int kModeAuto = 0;
	static constexpr int kModeByeDpi = 1;

	TgWsBridge() {
		_sslCtx = SSL_CTX_new(TLS_client_method());
		if (_sslCtx) {
			SSL_CTX_set_verify(_sslCtx, SSL_VERIFY_NONE, nullptr);
		}
	}

	~TgWsBridge() {
		stop();
		if (_sslCtx) {
			SSL_CTX_free(_sslCtx);
			_sslCtx = nullptr;
		}
	}

	bool start(int port, int mode, int byedpiPort) {
		stop();
		if (!_sslCtx) {
			return false;
		}
#ifdef Q_OS_WIN
		WSADATA wsa = {};
		WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
		NativeSocket srv = socket(AF_INET, SOCK_STREAM, 0);
		if (srv == kInvalidSocket) {
			return false;
		}
		int opt = 1;
		setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

		struct sockaddr_in addr = {};
		addr.sin_family = AF_INET;
		addr.sin_port = htons(uint16_t(port));
		inet_pton(AF_INET, kLocalHost, &addr.sin_addr);

		if (bind(srv, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) != 0
			|| listen(srv, 128) != 0) {
			CloseNativeSocket(srv);
			return false;
		}

		_mode.store(mode);
		_byedpiPort.store(byedpiPort);
		_preferByeDpi.store(mode == kModeByeDpi);
		_listenSocket.store(srv);
		_running.store(true);
		_acceptThread = std::thread([this, srv] {
			acceptLoop(srv);
		});
		return true;
	}

	void stop() {
		_running.store(false);
		const auto srv = _listenSocket.exchange(kInvalidSocket);
		if (srv != kInvalidSocket) {
			ShutdownNativeSocket(srv);
			CloseNativeSocket(srv);
		}
		if (_acceptThread.joinable()) {
			_acceptThread.join();
		}
	}

	[[nodiscard]] bool isRunning() const {
		return _running.load() && _listenSocket.load() != kInvalidSocket;
	}

private:
	void acceptLoop(NativeSocket srv) {
		while (_running.load()) {
			struct sockaddr_in cli = {};
			socklen_t clen = sizeof(cli);
			NativeSocket client = accept(srv, reinterpret_cast<struct sockaddr*>(&cli), &clen);
			if (client == kInvalidSocket) {
				if (!_running.load()) {
					break;
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
				continue;
			}
			int one = 1;
			setsockopt(client, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&one), sizeof(one));
			std::thread([this, client] {
				handleClient(client);
			}).detach();
		}
	}

	struct WsConn {
		NativeSocket sock = kInvalidSocket;
		SSL *ssl = nullptr;
	};

	WsConn connectWss(const std::string &host, bool viaByeDpi) {
		WsConn out;
		const auto bport = _byedpiPort.load();
		NativeSocket s = (viaByeDpi && bport > 0)
			? ConnectViaLocalSocks5(bport, host, 443, 3500)
			: ConnectTcp(host, 443, 3500);
		if (s == kInvalidSocket) {
			return out;
		}
		SSL *ssl = SSL_new(_sslCtx);
		if (!ssl) {
			CloseNativeSocket(s);
			return out;
		}
		SSL_set_fd(ssl, int(s));
		SSL_set_tlsext_host_name(ssl, host.c_str());
		if (SSL_connect(ssl) != 1) {
			SSL_free(ssl);
			CloseNativeSocket(s);
			return out;
		}

		uint8_t nonce[16] = {};
		RAND_bytes(nonce, 16);
		const auto wsKey = QByteArray(reinterpret_cast<const char*>(nonce), 16).toBase64().toStdString();
		const std::string req =
			"GET /apiws HTTP/1.1\r\n"
			"Host: " + host + "\r\n"
			"Upgrade: websocket\r\n"
			"Connection: Upgrade\r\n"
			"Sec-WebSocket-Key: " + wsKey + "\r\n"
			"Sec-WebSocket-Version: 13\r\n"
			"Sec-WebSocket-Protocol: binary\r\n"
			"Origin: https://web.telegram.org\r\n"
			"User-Agent: Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/126.0.0.0 Safari/537.36\r\n\r\n";

		if (!SslWriteAll(ssl, reinterpret_cast<const uint8_t*>(req.data()), req.size())) {
			SSL_free(ssl);
			CloseNativeSocket(s);
			return out;
		}

		std::string resp;
		resp.reserve(512);
		char ch = 0;
		while (resp.size() < 8192) {
			if (SSL_read(ssl, &ch, 1) <= 0) {
				SSL_free(ssl);
				CloseNativeSocket(s);
				return out;
			}
			resp.push_back(ch);
			if (resp.size() >= 4 && resp.compare(resp.size() - 4, 4, "\r\n\r\n") == 0) {
				break;
			}
		}
		if (resp.find(" 101 ") == std::string::npos) {
			SSL_free(ssl);
			CloseNativeSocket(s);
			return out;
		}

		SetSocketTimeoutMs(s, 0);
		out.sock = s;
		out.ssl = ssl;
		return out;
	}

	WsConn openTelegramWss(int dc) {
		const std::string host = "kws" + std::to_string(dc) + ".web.telegram.org";
		const bool tryByeDpiFirst = (_mode.load() == kModeByeDpi) || _preferByeDpi.load();
		const int bport = _byedpiPort.load();

		if (tryByeDpiFirst && bport > 0) {
			auto c = connectWss(host, true);
			if (c.ssl) {
				return c;
			}
			c = connectWss(host, false);
			if (c.ssl) {
				if (_mode.load() == kModeAuto) {
					_preferByeDpi.store(false);
				}
				return c;
			}
			return {};
		}

		auto c = connectWss(host, false);
		if (c.ssl) {
			return c;
		}
		if (bport > 0) {
			c = connectWss(host, true);
			if (c.ssl) {
				if (_mode.load() == kModeAuto) {
					_preferByeDpi.store(true);
				}
				return c;
			}
		}
		return {};
	}

	void handleClient(NativeSocket client) {
		SetSocketTimeoutMs(client, 5000);
		uint8_t head[2] = {};
		if (!RecvExact(client, head, 2) || head[0] != 0x05 || head[1] == 0) {
			CloseNativeSocket(client);
			return;
		}
		std::vector<uint8_t> methods(head[1]);
		if (!RecvExact(client, methods.data(), methods.size())) {
			CloseNativeSocket(client);
			return;
		}
		const bool hasNoAuth = std::find(methods.begin(), methods.end(), 0x00) != methods.end();
		const uint8_t authReply[2] = { 0x05, hasNoAuth ? uint8_t(0x00) : uint8_t(0xFF) };
		if (!SendAll(client, authReply, 2) || !hasNoAuth) {
			CloseNativeSocket(client);
			return;
		}

		uint8_t reqHead[4] = {};
		if (!RecvExact(client, reqHead, 4) || reqHead[0] != 0x05 || reqHead[1] != 0x01) {
			SendSocks5Reply(client, 0x07);
			CloseNativeSocket(client);
			return;
		}
		std::vector<uint8_t> rawIp;
		std::string dstHost;
		if (reqHead[3] == 0x01) {
			rawIp.resize(4);
			if (!RecvExact(client, rawIp.data(), 4)) {
				CloseNativeSocket(client);
				return;
			}
			char ipStr[INET_ADDRSTRLEN] = {};
			inet_ntop(AF_INET, rawIp.data(), ipStr, sizeof(ipStr));
			dstHost = ipStr;
		} else if (reqHead[3] == 0x04) {
			rawIp.resize(16);
			if (!RecvExact(client, rawIp.data(), 16)) {
				CloseNativeSocket(client);
				return;
			}
			char ipStr[INET6_ADDRSTRLEN] = {};
			inet_ntop(AF_INET6, rawIp.data(), ipStr, sizeof(ipStr));
			dstHost = ipStr;
		} else if (reqHead[3] == 0x03) {
			uint8_t dlen = 0;
			if (!RecvExact(client, &dlen, 1) || dlen == 0) {
				SendSocks5Reply(client, 0x01);
				CloseNativeSocket(client);
				return;
			}
			dstHost.resize(dlen);
			if (!RecvExact(client, reinterpret_cast<uint8_t*>(dstHost.data()), dlen)) {
				CloseNativeSocket(client);
				return;
			}
		} else {
			SendSocks5Reply(client, 0x08);
			CloseNativeSocket(client);
			return;
		}
		uint8_t portBytes[2] = {};
		if (!RecvExact(client, portBytes, 2)) {
			CloseNativeSocket(client);
			return;
		}
		const int dstPort = (int(portBytes[0]) << 8) | int(portBytes[1]);
		SetSocketTimeoutMs(client, 0);

		const int dc = ResolveTelegramDc(rawIp, dstHost);
		if (dc > 0) {
			auto ws = openTelegramWss(dc);
			if (ws.ssl) {
				SendSocks5Reply(client, 0x00);
				bridgeWs(client, ws);
				SSL_free(ws.ssl);
				CloseNativeSocket(ws.sock);
				CloseNativeSocket(client);
				return;
			}
		}

		// Raw TCP fallback via ByeDPI or direct
		const int bport = _byedpiPort.load();
		NativeSocket up = (bport > 0)
			? ConnectViaLocalSocks5(bport, dstHost, dstPort, 3500)
			: ConnectTcp(dstHost, dstPort, 3500);
		if (up == kInvalidSocket) {
			SendSocks5Reply(client, 0x05);
			CloseNativeSocket(client);
			return;
		}
		SetSocketTimeoutMs(up, 0);
		SendSocks5Reply(client, 0x00);
		bridgeRaw(client, up);
		CloseNativeSocket(up);
		CloseNativeSocket(client);
	}

	void bridgeWs(NativeSocket client, WsConn ws) {
		std::mutex wsWriteMutex;
		std::atomic<bool> alive{ true };

		std::thread rx([&] {
			std::vector<uint8_t> payload;
			while (alive.load() && _running.load()) {
				uint8_t hdr[2] = {};
				if (!SslReadExact(ws.ssl, hdr, 2)) {
					break;
				}
				const uint8_t opcode = hdr[0] & 0x0F;
				const bool masked = (hdr[1] & 0x80) != 0;
				uint64_t plen = hdr[1] & 0x7F;
				if (plen == 126) {
					uint8_t ext[2] = {};
					if (!SslReadExact(ws.ssl, ext, 2)) break;
					plen = (uint64_t(ext[0]) << 8) | uint64_t(ext[1]);
				} else if (plen == 127) {
					uint8_t ext[8] = {};
					if (!SslReadExact(ws.ssl, ext, 8)) break;
					plen = 0;
					for (int i = 0; i < 8; ++i) {
						plen = (plen << 8) | uint64_t(ext[i]);
					}
				}
				if (plen > 16 * 1024 * 1024) {
					break;
				}
				uint8_t mkey[4] = {};
				if (masked && !SslReadExact(ws.ssl, mkey, 4)) {
					break;
				}
				payload.resize(size_t(plen));
				if (plen > 0 && !SslReadExact(ws.ssl, payload.data(), size_t(plen))) {
					break;
				}
				if (masked) {
					for (size_t i = 0; i < payload.size(); ++i) {
						payload[i] ^= mkey[i & 3];
					}
				}
				if (opcode == 0x02 || opcode == 0x00 || opcode == 0x01) {
					if (!payload.empty() && !SendAll(client, payload.data(), payload.size())) {
						break;
					}
				} else if (opcode == 0x09) {
					std::lock_guard<std::mutex> lock(wsWriteMutex);
					if (!WriteWsFrame(ws.ssl, 0x0A, payload.data(), payload.size())) {
						break;
					}
				} else if (opcode == 0x08) {
					break;
				}
			}
			alive.store(false);
			ShutdownNativeSocket(client);
		});

		std::vector<uint8_t> buf(32 * 1024);
		while (alive.load() && _running.load()) {
			const auto n = recv(client, reinterpret_cast<char*>(buf.data()), int(buf.size()), 0);
			if (n <= 0) {
				break;
			}
			std::lock_guard<std::mutex> lock(wsWriteMutex);
			if (!WriteWsFrame(ws.ssl, 0x02, buf.data(), size_t(n))) {
				break;
			}
		}
		alive.store(false);
		ShutdownNativeSocket(ws.sock);
		ShutdownNativeSocket(client);
		if (rx.joinable()) {
			rx.join();
		}
	}

	void bridgeRaw(NativeSocket client, NativeSocket up) {
		std::atomic<bool> alive{ true };
		std::thread rx([&] {
			std::vector<uint8_t> buf(32 * 1024);
			while (alive.load() && _running.load()) {
				const auto n = recv(up, reinterpret_cast<char*>(buf.data()), int(buf.size()), 0);
				if (n <= 0 || !SendAll(client, buf.data(), size_t(n))) {
					break;
				}
			}
			alive.store(false);
			ShutdownNativeSocket(client);
		});

		std::vector<uint8_t> buf(32 * 1024);
		while (alive.load() && _running.load()) {
			const auto n = recv(client, reinterpret_cast<char*>(buf.data()), int(buf.size()), 0);
			if (n <= 0 || !SendAll(up, buf.data(), size_t(n))) {
				break;
			}
		}
		alive.store(false);
		ShutdownNativeSocket(up);
		ShutdownNativeSocket(client);
		if (rx.joinable()) {
			rx.join();
		}
	}

	SSL_CTX *_sslCtx = nullptr;
	std::atomic<bool> _running{ false };
	std::atomic<int> _mode{ kModeAuto };
	std::atomic<int> _byedpiPort{ 0 };
	std::atomic<bool> _preferByeDpi{ false };
	std::atomic<NativeSocket> _listenSocket{ kInvalidSocket };
	std::thread _acceptThread;
};

DpiProxyManager::DpiProxyManager()
: _wsBridge(std::make_unique<TgWsBridge>()) {
}

DpiProxyManager &DpiProxyManager::Instance() {
	static DpiProxyManager manager;
	return manager;
}

DpiProxyManager::~DpiProxyManager() {
	std::lock_guard<std::mutex> lock(_mutex);
	stopAllLocked();
}

QStringList DpiProxyManager::PresetTitles(bool ru) {
	if (ru) {
		return {
			u"TG-WS Авто (Рекомендуется)"_q,
			u"TG-WS + ByeDPI (Ростелеком / Мобильные)"_q,
			u"ByeDPI · Проводной интернет"_q,
			u"ByeDPI · Агрессивный"_q,
			u"Свой пресет (ciadpi)"_q,
		};
	}
	return {
		u"TG-WS Auto (Recommended)"_q,
		u"TG-WS + ByeDPI (Rostelecom / Mobile)"_q,
		u"ByeDPI · Wired ISP"_q,
		u"ByeDPI · Aggressive"_q,
		u"Custom preset (ciadpi)"_q,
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
	if (_activePort.load() <= 0) {
		return false;
	}
	return (_wsBridge && _wsBridge->isRunning()) || (is_byedpi_proxy_running() != 0);
}

int DpiProxyManager::activePort() const {
	return _activePort.load();
}

void DpiProxyManager::startIfEnabled() {
	if (CurrentSettings().enableDpiBypass) {
		start();
	}
}

bool DpiProxyManager::startNativeLocked(int port, const QString &rawArgs) {
	auto argvStrings = BuildArgv(port, rawArgs);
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
		return true;
	}
	stop_byedpi_proxy();
	if (_worker.joinable()) {
		_worker.join();
	}
	return false;
}

void DpiProxyManager::start() {
	int startedPort = 0;
	{
		std::lock_guard<std::mutex> lock(_mutex);
		if (isRunning()) {
			startedPort = _activePort.load();
		} else {
			stopAllLocked();
			const auto s = CurrentSettings();
			const bool useTgWs = (s.dpiBypassPreset == kPresetBasic
				|| s.dpiBypassPreset == kPresetMobile);

			if (useTgWs && _wsBridge) {
				const auto clientPort = FindAvailablePort(kDefaultPort);
				if (clientPort > 0) {
					int internalPort = 0;
					const auto candidate = FindAvailablePort(clientPort + 1);
					if (candidate > 0
						&& startNativeLocked(
							candidate,
							QString::fromLatin1(kTgWsByeDpiTlsArgs))) {
						internalPort = candidate;
					}
					const auto wsMode = (s.dpiBypassPreset == kPresetMobile)
						? TgWsBridge::kModeByeDpi
						: TgWsBridge::kModeAuto;
					if (_wsBridge->start(clientPort, wsMode, internalPort)) {
						_activePort.store(clientPort);
						startedPort = clientPort;
					} else {
						stopAllLocked();
					}
				}
			} else {
				const auto port = FindAvailablePort(kDefaultPort);
				if (port > 0) {
					const auto rawArgs = ArgsForPreset(
						s.dpiBypassPreset,
						s.dpiBypassCustomArgs);
					if (startNativeLocked(port, rawArgs)) {
						_activePort.store(port);
						startedPort = port;
					} else {
						stopAllLocked();
					}
				}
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
		stopAllLocked();
	}
	disableTelegramProxyIfLocal(portSnapshot);
}

void DpiProxyManager::shutdown() {
	std::lock_guard<std::mutex> lock(_mutex);
	_activePort.store(0);
	stopAllLocked();
}

void DpiProxyManager::restart() {
	{
		std::lock_guard<std::mutex> lock(_mutex);
		stopAllLocked();
		_activePort.store(0);
	}
	if (CurrentSettings().enableDpiBypass) {
		start();
	} else {
		disableTelegramProxyIfLocal(0);
	}
}

void DpiProxyManager::stopAllLocked() {
	if (_wsBridge) {
		_wsBridge->stop();
	}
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
			(void)proxySettings.removeFromList(oldProxy);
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
