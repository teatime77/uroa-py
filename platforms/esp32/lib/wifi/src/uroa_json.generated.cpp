/**
 * @file uroa_json.generated.cpp
 * @brief JSONの読み書きと既存Wi-Fi窓口への配送。手動編集しない。
 */
#include "uroa_json.generated.h"
#include "uroa_wifi.h"
#include <memory>
#include <new>
namespace uroa {
    namespace jsonwire {
        void writeEndpointFields(JsonObject out, const String &id, const String &name, const String &host, const String &ip, uint32_t port, uint32_t wsPort, uint32_t cameraPort, bool camera) {
            out["id"] = id;
            out["name"] = name;
            out["host"] = host;
            out["ip"] = ip;
            out["port"] = port;
            out["wsPort"] = wsPort;
            out["cameraPort"] = cameraPort;
            out["camera"] = camera;
        }
        void writeProvisionStatus(JsonObject out, const String &state, const String &error) {
            out["state"] = state;
            out["error"] = error;
        }
        void writeSecretField(JsonObject out, const String &key) {
            out["key"] = key;
        }
        ProvisionQuery readProvisionQuery(JsonVariantConst input) {
            ProvisionQuery value{};
            value.op = input["op"] | "";
            value.page = input["page"] | int32_t(0);
            return value;
        }
        ProvisionConfigure readProvisionConfigure(JsonVariantConst input) {
            ProvisionConfigure value{};
            value.op = input["op"] | "";
            value.ssid = input["ssid"] | "";
            value.password = input["password"] | "";
            return value;
        }
        void writeWifiNetworkRow(JsonObject out, const String &ssid, int32_t rssi, bool open) {
            out["ssid"] = ssid;
            out["rssi"] = rssi;
            out["open"] = open;
        }
        HttpClaim readHttpClaim(JsonVariantConst input) {
            HttpClaim value{};
            value.challenge = input["challenge"] | "";
            value.proof = input["proof"] | "";
            return value;
        }
        SocketClaim readSocketClaim(JsonVariantConst input) {
            SocketClaim value{};
            value.op = input["op"] | "";
            value.challenge = input["challenge"] | "";
            value.proof = input["proof"] | "";
            value.origin = input["origin"] | "";
            return value;
        }
        void writeReadyFields(JsonObject out, const String &session, const String &proof) {
            out["session"] = session;
            out["proof"] = proof;
        }
        SocketCommand readSocketCommand(JsonVariantConst input) {
            SocketCommand value{};
            value.op = input["op"] | "";
            value.session = input["session"] | "";
            value.counter = input["counter"] | uint32_t(0);
            value.data = input["data"] | "";
            value.mac = input["mac"] | "";
            return value;
        }
        void writeReadReply(JsonObject out, const String &session, const String &counter, const String &data, const String &proof) {
            out["session"] = session;
            out["counter"] = counter;
            out["data"] = data;
            out["proof"] = proof;
        }
        void writeSignedFields(JsonObject out, const String &session, const String &counter, const String &proof) {
            out["session"] = session;
            out["counter"] = counter;
            out["proof"] = proof;
        }
        void writeSocketPacket(JsonObject out, const String &data, uint32_t counter, const String &proof) {
            out["data"] = data;
            out["counter"] = counter;
            out["proof"] = proof;
        }
        const char AcceptedJson[] = "{\"accepted\":true}";
        void writeChallengeFields(JsonObject out, const String &challenge) {
            out["challenge"] = challenge;
        }
        void writeListPaging(JsonObject out, uint32_t pages) {
            out["pages"] = pages;
        }
        ProvisionOperation provisionOperation(const String &value) {
            if (value == "info") {
                return ProvisionOperation::PROVISION_INFO;
            }
            if (value == "scan") {
                return ProvisionOperation::PROVISION_SCAN;
            }
            if (value == "list") {
                return ProvisionOperation::PROVISION_LIST;
            }
            if (value == "configure") {
                return ProvisionOperation::PROVISION_CONFIGURE;
            }
            if (value == "forget") {
                return ProvisionOperation::PROVISION_FORGET;
            }
            return ProvisionOperation::PROVISION_UNKNOWN;
        }
        const Route &route(Resource resource) {
            static const Route routes[] = {
                {"", "", 0, 0, ""},
                {"/info", "", 0, 0, ""},
                {"/claim", "", 0, 0, ""},
                {"/command", "command", 10, 10, ""},
                {"/device-info", "device-info", 0, 20, ""},
                {"/bytecode", "bytecode", 10, 1024, ""},
                {"/bytecode-result", "", 20, 20, ""},
                {"/debug-control", "debug-control", 8, 20, ""},
                {"/debug-result", "", 20, 20, ""},
                {"/debug-event", "", 20, 20, ""},
                {"/debug-data", "", 1, 20, ""},
                {"/rpc-control", "rpc-control", 8, 1024, ""},
                {"/rpc-result", "", 20, 20, ""},
                {"/rpc-event", "", 20, 20, ""},
                {"/rpc-data", "", 0, 1024, ""},
                {"/events", "", 0, 0, ""},
                {"/release", "", 0, 0, ""},
                {"/capture", "", 0, 1048576, "image/jpeg"},
            };
            return routes[static_cast<size_t>(resource)];
        }
        Resource resource(const String &path) {
            if (path == "/info") {
                return Resource::Info;
            }
            if (path == "/claim") {
                return Resource::Claim;
            }
            if (path == "/command") {
                return Resource::Command;
            }
            if (path == "/device-info") {
                return Resource::DeviceInfo;
            }
            if (path == "/bytecode") {
                return Resource::Bytecode;
            }
            if (path == "/bytecode-result") {
                return Resource::BytecodeResult;
            }
            if (path == "/debug-control") {
                return Resource::DebugControl;
            }
            if (path == "/debug-result") {
                return Resource::DebugResult;
            }
            if (path == "/debug-event") {
                return Resource::DebugEvent;
            }
            if (path == "/debug-data") {
                return Resource::DebugData;
            }
            if (path == "/rpc-control") {
                return Resource::RpcControl;
            }
            if (path == "/rpc-result") {
                return Resource::RpcResult;
            }
            if (path == "/rpc-event") {
                return Resource::RpcEvent;
            }
            if (path == "/rpc-data") {
                return Resource::RpcData;
            }
            if (path == "/events") {
                return Resource::Events;
            }
            if (path == "/release") {
                return Resource::Release;
            }
            if (path == "/capture") {
                return Resource::Capture;
            }
            return Resource::Unknown;
        }
    }
    /**
     * @brief 定義済みの認証後HTTP/WS書込みを既存コールバックへ配送する。
     * @param path 署名検証に使ったパス。
     * @param payload 既存の16進本文。
     * @param sessionGeneration 検証済み接続世代。
     * @return 内容と現在世代が一致して配送できたらtrue。
     */
    bool WifiNetwork::dispatchControl(const String &path, const String &payload, uint32_t sessionGeneration) {
        return receiveChannel(path, payload, sessionGeneration);
    }
    /**
     * @brief 定義から既存のHTTP窓口とOPTIONSを登録する。
     */
    void WifiNetwork::registerGeneratedControlRoutes() {
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::Info).path, HTTP_GET, &WifiNetwork::info);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::Info).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::Claim).path, HTTP_POST, &WifiNetwork::claimHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::Claim).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::Command).path, HTTP_POST, &WifiNetwork::controlHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::Command).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::DeviceInfo).path, HTTP_POST, &WifiNetwork::controlHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::DeviceInfo).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::Bytecode).path, HTTP_POST, &WifiNetwork::controlHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::Bytecode).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::BytecodeResult).path, HTTP_GET, &WifiNetwork::controlValueHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::BytecodeResult).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::DebugControl).path, HTTP_POST, &WifiNetwork::controlHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::DebugControl).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::DebugResult).path, HTTP_GET, &WifiNetwork::controlValueHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::DebugResult).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::DebugEvent).path, HTTP_GET, &WifiNetwork::controlValueHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::DebugEvent).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::DebugData).path, HTTP_GET, &WifiNetwork::controlValueHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::DebugData).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::RpcControl).path, HTTP_POST, &WifiNetwork::controlHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::RpcControl).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::RpcResult).path, HTTP_GET, &WifiNetwork::controlValueHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::RpcResult).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::RpcEvent).path, HTTP_GET, &WifiNetwork::controlValueHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::RpcEvent).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::RpcData).path, HTTP_GET, &WifiNetwork::controlValueHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::RpcData).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::Events).path, HTTP_GET, &WifiNetwork::eventsHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::Events).path, HTTP_OPTIONS, &WifiNetwork::options);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::Release).path, HTTP_POST, &WifiNetwork::releaseHTTP);
        registerRoute(httpServer, jsonwire::route(jsonwire::Resource::Release).path, HTTP_OPTIONS, &WifiNetwork::options);
    }
    /**
     * @brief 定義から既存のHTTP窓口とOPTIONSを登録する。
     */
    void WifiNetwork::registerGeneratedCameraRoutes() {
        registerRoute(cameraServer, jsonwire::route(jsonwire::Resource::Capture).path, HTTP_GET, &WifiNetwork::imageHTTP);
        registerRoute(cameraServer, jsonwire::route(jsonwire::Resource::Capture).path, HTTP_OPTIONS, &WifiNetwork::options);
    }
}
