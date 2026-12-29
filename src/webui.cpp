/* 
 *  webui.cpp is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
 *  
 *  Copyright 2022 Alexander Reinert
 *  
 *  The HB-RF-ETH firmware is licensed under a
 *  Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License.
 *  
 *  You should have received a copy of the license along with this
 *  work.  If not, see <http://creativecommons.org/licenses/by-nc-sa/4.0/>.
 *  
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 *  
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/param.h>
#include "webui.h"
#include "esp_log.h"
#include "cJSON.h"
#include "esp_ota_ops.h"
#include "systemcontrol.h"
#include "mbedtls/md.h"
#include "mbedtls/base64.h"
#include "esp_timer.h"
#include "lwip/sockets.h"
#include "loginguard.h"
#include "uploadhelpers.h"

static const char *TAG = "WebUI";

#define EMBED_HANDLER(_uri, _resource, _contentType)                   \
    extern const char _resource[] asm("_binary_" #_resource "_start"); \
    extern const size_t _resource##_length asm(#_resource "_length");  \
    esp_err_t _resource##_handler_func(httpd_req_t *req)               \
    {                                                                  \
        httpd_resp_set_type(req, _contentType);                        \
        httpd_resp_set_hdr(req, "Content-Encoding", "gzip");           \
        httpd_resp_send(req, _resource, _resource##_length);           \
        return ESP_OK;                                                 \
    };                                                                 \
    httpd_uri_t _resource##_handler = {                                \
        .uri = _uri,                                                   \
        .method = HTTP_GET,                                            \
        .handler = _resource##_handler_func,                           \
        .user_ctx = NULL};

EMBED_HANDLER("/*", index_html_gz, "text/html")
EMBED_HANDLER("/main.1e43358e.js", main_1e43358e_js_gz, "application/javascript")
EMBED_HANDLER("/main.1e43358e.css", main_1e43358e_css_gz, "text/css")
EMBED_HANDLER("/favicon.26242483.ico", favicon_26242483_ico_gz, "image/x-icon")

static Settings *_settings;
static LED *_statusLED;
static SysInfo *_sysInfo;
static UpdateCheck *_updateCheck;
static Ethernet *_ethernet;
static RawUartUdpListener *_rawUartUdpListener;
static RadioModuleConnector *_radioModuleConnector;
static RadioModuleDetector *_radioModuleDetector;
static DeviceStatus *_deviceStatus;
static char _token[46];
static LoginGuard _loginGuard;

// Creates a new session token, all existing sessions become invalid.
// After startup only called from the HTTP server task, so _token needs no lock.
static void renew_token()
{
    uint8_t random[32];
    esp_fill_random(random, sizeof(random));
    const char *serial = _sysInfo->getSerialNumber();

    unsigned char shaResult[32];

    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0);
    mbedtls_md_starts(&ctx);
    mbedtls_md_update(&ctx, random, sizeof(random));
    mbedtls_md_update(&ctx, (const unsigned char *)serial, strlen(serial));
    mbedtls_md_finish(&ctx, shaResult);
    mbedtls_md_free(&ctx);

    size_t tokenLength;
    mbedtls_base64_encode((unsigned char *)_token, sizeof(_token), &tokenLength, shaResult, sizeof(shaResult));
    _token[tokenLength] = 0;
}

// The web UI stores both together, defaultPassword is only sent along with a token
static void add_session(cJSON *root)
{
    cJSON_AddStringToObject(root, "token", _token);
    cJSON_AddBoolToObject(root, "defaultPassword", _settings->isDefaultAdminPassword());
}

// IPv4 address of the client. All IPv6 clients share the value 0.
static uint32_t get_client_address(httpd_req_t *req)
{
    struct sockaddr_in6 addr;
    socklen_t len = sizeof(addr);
    if (getpeername(httpd_req_to_sockfd(req), (struct sockaddr *)&addr, &len) != 0)
        return 0;

    if (addr.sin6_family == AF_INET)
        return ((struct sockaddr_in *)&addr)->sin_addr.s_addr;

    // the server listens on IPv6, IPv4 clients have a mapped address (::ffff:a.b.c.d)
    const uint32_t *words = addr.sin6_addr.un.u32_addr;
    if (words[0] == 0 && words[1] == 0 && words[2] == htonl(0xffff))
        return words[3];

    return 0;
}

const char *ip2str(ip4_addr_t addr, ip4_addr_t fallback)
{
    if (addr.addr == IPADDR_ANY || addr.addr == IPADDR_NONE)
    {
        if (fallback.addr == IPADDR_ANY || fallback.addr == IPADDR_NONE)
        {
            return "";
        }
        return ip4addr_ntoa(&fallback);
    }
    return ip4addr_ntoa(&addr);
}

const char *ip2str(ip4_addr_t addr)
{
    if (addr.addr == IPADDR_ANY || addr.addr == IPADDR_NONE)
    {
        return "";
    }
    return ip4addr_ntoa(&addr);
}

void formatRadioMAC(uint32_t radioMAC, char *buf)
{
    if (radioMAC == 0)
    {
        sprintf(buf, "n/a");
    }
    else
    {
        sprintf(buf, "0x%06X", radioMAC);
    }
}

// Receives the complete request body into buffer (zero terminated).
// Returns the number of bytes received or -1 on error / if the body is too large.
int receive_body(httpd_req_t *req, char *buffer, size_t bufferSize)
{
    if (req->content_len >= bufferSize)
        return -1;

    size_t received = 0;
    while (received < req->content_len)
    {
        int len = httpd_req_recv(req, buffer + received, req->content_len - received);
        if (len == HTTPD_SOCK_ERR_TIMEOUT)
            continue;
        if (len <= 0)
            return -1;
        received += len;
    }

    buffer[received] = 0;
    return received;
}

esp_err_t validate_auth(httpd_req_t *req)
{
    char auth[60] = {0};
    if (httpd_req_get_hdr_value_str(req, "Authorization", auth, sizeof(auth)) != ESP_OK)
        return ESP_FAIL;

    if (strncmp(auth, "Token ", 6) != 0)
        return ESP_FAIL;

    if (strcmp(auth + 6, _token) != 0)
        return ESP_FAIL;

    return ESP_OK;
}

esp_err_t post_login_json_handler_func(httpd_req_t *req)
{
    char buffer[1024];
    int len = httpd_req_recv(req, buffer, sizeof(buffer) - 1);

    if (len > 0)
    {
        buffer[len] = 0;

        uint32_t client = get_client_address(req);
        int64_t now = esp_timer_get_time() / 1000;
        int retryAfter = _loginGuard.secondsToWait(client, now);
        // while the client has to wait, the password is not even checked
        bool isBlocked = retryAfter > 0;

        cJSON *root = cJSON_Parse(buffer);

        char *password = cJSON_GetStringValue(cJSON_GetObjectItem(root, "password"));

        bool isAuthenticated = !isBlocked && (password != NULL) && (strcmp(password, _settings->getAdminPassword()) == 0);

        cJSON_Delete(root);

        if (isAuthenticated)
        {
            _loginGuard.loginSucceeded(client, now);
        }
        else if (!isBlocked)
        {
            _loginGuard.loginFailed(client, now);
            retryAfter = _loginGuard.secondsToWait(client, now);
            ESP_LOGW(TAG, "Login failed, next attempt possible in %d s", retryAfter);
        }

        char retryAfterHeader[12];
        if (isBlocked)
        {
            snprintf(retryAfterHeader, sizeof(retryAfterHeader), "%d", retryAfter);
            httpd_resp_set_status(req, "429 Too Many Requests");
            httpd_resp_set_hdr(req, "Retry-After", retryAfterHeader);
        }

        httpd_resp_set_type(req, "application/json");
        root = cJSON_CreateObject();

        cJSON_AddBoolToObject(root, "isAuthenticated", isAuthenticated);
        if (isAuthenticated)
        {
            add_session(root);
        }
        else
        {
            cJSON_AddNumberToObject(root, "retryAfter", retryAfter);
        }

        const char *json = cJSON_Print(root);
        httpd_resp_sendstr(req, json);
        free((void *)json);
        cJSON_Delete(root);

        return ESP_OK;
    }

    return ESP_FAIL;
}

httpd_uri_t post_login_json_handler = {
    .uri = "/login.json",
    .method = HTTP_POST,
    .handler = post_login_json_handler_func,
    .user_ctx = NULL};

esp_err_t get_sysinfo_json_handler_func(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/json");
    cJSON *root = cJSON_CreateObject();

    cJSON *sysinfo = cJSON_AddObjectToObject(root, "sysInfo");

    cJSON_AddStringToObject(sysinfo, "serial", _sysInfo->getSerialNumber());
    cJSON_AddStringToObject(sysinfo, "currentVersion", _sysInfo->getCurrentVersion());
    cJSON_AddStringToObject(sysinfo, "latestVersion", _updateCheck->getLatestVersion());

    cJSON_AddNumberToObject(sysinfo, "memoryUsage", _sysInfo->getMemoryUsage());
    cJSON_AddNumberToObject(sysinfo, "cpuUsage", _sysInfo->getCpuUsage());

    cJSON_AddStringToObject(sysinfo, "rawUartRemoteAddress", ip2str(_rawUartUdpListener->getConnectedRemoteAddress()));
    cJSON_AddBoolToObject(sysinfo, "ccuRestartRequired", _rawUartUdpListener->isCcuRestartRequired());
    cJSON_AddStringToObject(sysinfo, "resetReason", SystemControl::getResetReason());

    switch (_radioModuleDetector->getRadioModuleType())
    {
    case RADIO_MODULE_HM_MOD_RPI_PCB:
        cJSON_AddStringToObject(sysinfo, "radioModuleType", "HM-MOD-RPI-PCB");
        break;
    case RADIO_MODULE_RPI_RF_MOD:
        cJSON_AddStringToObject(sysinfo, "radioModuleType", "RPI-RF-MOD");
        break;
    default:
        cJSON_AddStringToObject(sysinfo, "radioModuleType", "-");
        break;
    }
    cJSON_AddStringToObject(sysinfo, "radioModuleSerial", _radioModuleDetector->getSerial());
    char radioMAC[9];
    formatRadioMAC(_radioModuleDetector->getBidCosRadioMAC(), radioMAC);
    cJSON_AddStringToObject(sysinfo, "radioModuleBidCosRadioMAC", radioMAC);
    formatRadioMAC(_radioModuleDetector->getHmIPRadioMAC(), radioMAC);
    cJSON_AddStringToObject(sysinfo, "radioModuleHmIPRadioMAC", radioMAC);
    cJSON_AddStringToObject(sysinfo, "radioModuleSGTIN", _radioModuleDetector->getSGTIN());

    const char *json = cJSON_Print(root);
    httpd_resp_sendstr(req, json);
    free((void *)json);
    cJSON_Delete(root);

    return ESP_OK;
}

httpd_uri_t get_sysinfo_json_handler = {
    .uri = "/sysinfo.json",
    .method = HTTP_GET,
    .handler = get_sysinfo_json_handler_func,
    .user_ctx = NULL};

// Public, read-only REST API with a stable format, see README.md
esp_err_t get_api_status_handler_func(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

    cJSON *root = _deviceStatus->toJson();
    const char *json = cJSON_Print(root);
    httpd_resp_sendstr(req, json);
    free((void *)json);
    cJSON_Delete(root);

    return ESP_OK;
}

httpd_uri_t get_api_status_handler = {
    .uri = "/api/v1/status",
    .method = HTTP_GET,
    .handler = get_api_status_handler_func,
    .user_ctx = NULL};

void add_settings(cJSON *root)
{
    cJSON *settings = cJSON_AddObjectToObject(root, "settings");

    cJSON_AddStringToObject(settings, "hostname", _settings->getHostname());

    cJSON_AddBoolToObject(settings, "useDHCP", _settings->getUseDHCP());

    ip4_addr_t currentIP, currentNetmask, currentGateway, currentDNS1, currentDNS2;
    _ethernet->getNetworkSettings(&currentIP, &currentNetmask, &currentGateway, &currentDNS1, &currentDNS2);
    cJSON_AddStringToObject(settings, "localIP", ip2str(_settings->getLocalIP(), currentIP));
    cJSON_AddStringToObject(settings, "netmask", ip2str(_settings->getNetmask(), currentNetmask));
    cJSON_AddStringToObject(settings, "gateway", ip2str(_settings->getGateway(), currentGateway));
    cJSON_AddStringToObject(settings, "dns1", ip2str(_settings->getDns1(), currentDNS1));
    cJSON_AddStringToObject(settings, "dns2", ip2str(_settings->getDns2(), currentDNS2));

    cJSON_AddNumberToObject(settings, "timesource", _settings->getTimesource());

    cJSON_AddNumberToObject(settings, "dcfOffset", _settings->getDcfOffset());

    cJSON_AddNumberToObject(settings, "gpsBaudrate", _settings->getGpsBaudrate());

    cJSON_AddStringToObject(settings, "ntpServer", _settings->getNtpServer());

    cJSON_AddNumberToObject(settings, "ledBrightness", _settings->getLEDBrightness());

    cJSON_AddBoolToObject(settings, "mqttEnabled", _settings->getMqttEnabled());
    cJSON_AddStringToObject(settings, "mqttServer", _settings->getMqttServer());
    cJSON_AddNumberToObject(settings, "mqttPort", _settings->getMqttPort());
    cJSON_AddStringToObject(settings, "mqttUser", _settings->getMqttUser());
    // the password is never sent back, only whether one is stored
    cJSON_AddBoolToObject(settings, "mqttPasswordSet", strlen(_settings->getMqttPassword()) > 0);
    cJSON_AddStringToObject(settings, "mqttTopicPrefix", _settings->getMqttTopicPrefix());
    cJSON_AddNumberToObject(settings, "mqttInterval", _settings->getMqttInterval());
    cJSON_AddBoolToObject(settings, "mqttHaDiscovery", _settings->getMqttHaDiscovery());
    cJSON_AddBoolToObject(settings, "mqttCommands", _settings->getMqttCommands());

    cJSON_AddBoolToObject(settings, "networkWatchdog", _settings->getNetworkWatchdogEnabled());
    cJSON_AddNumberToObject(settings, "networkWatchdogTimeout", _settings->getNetworkWatchdogTimeout());

    cJSON_AddStringToObject(settings, "updateRepo", _settings->getUpdateRepo());
    cJSON_AddNumberToObject(settings, "updateInterval", _settings->getUpdateInterval());
    cJSON_AddBoolToObject(settings, "updateAuto", _settings->getUpdateAuto());
}

// Settings that are only applied at startup. Used to tell the user whether a restart is needed.
static void restartRelevantSettings(char *buf, size_t len)
{
    snprintf(buf, len, "%s|%d|%08x|%08x|%08x|%08x|%08x|%d|%d|%d|%s|%d|%s|%d|%s|%s|%s|%d|%d|%d",
             _settings->getHostname(), _settings->getUseDHCP(),
             (unsigned)_settings->getLocalIP().addr, (unsigned)_settings->getNetmask().addr, (unsigned)_settings->getGateway().addr,
             (unsigned)_settings->getDns1().addr, (unsigned)_settings->getDns2().addr,
             (int)_settings->getTimesource(), _settings->getDcfOffset(), _settings->getGpsBaudrate(), _settings->getNtpServer(),
             _settings->getMqttEnabled(), _settings->getMqttServer(), _settings->getMqttPort(), _settings->getMqttUser(),
             _settings->getMqttPassword(), _settings->getMqttTopicPrefix(), _settings->getMqttInterval(),
             _settings->getMqttHaDiscovery(), _settings->getMqttCommands());
}

esp_err_t get_settings_json_handler_func(httpd_req_t *req)
{
    if (validate_auth(req) != ESP_OK)
    {
        httpd_resp_set_status(req, "401 Not authorized");
        httpd_resp_sendstr(req, "401 Not authorized");
        return ESP_OK;
    }

    httpd_resp_set_type(req, "application/json");
    cJSON *root = cJSON_CreateObject();

    add_settings(root);

    const char *json = cJSON_Print(root);
    httpd_resp_sendstr(req, json);
    free((void *)json);
    cJSON_Delete(root);

    return ESP_OK;
}

httpd_uri_t get_settings_json_handler = {
    .uri = "/settings.json",
    .method = HTTP_GET,
    .handler = get_settings_json_handler_func,
    .user_ctx = NULL};

ip4_addr_t cJSON_GetIPAddrValue(const cJSON *item)
{
    ip4_addr_t res{.addr = IPADDR_ANY};

    if (cJSON_IsString(item))
    {
        ip4addr_aton(item->valuestring, &res);
    }

    return res;
}

bool cJSON_GetBoolValue(const cJSON *item)
{
    if (cJSON_IsBool(item))
    {
        return item->type == cJSON_True;
    }

    return false;
}

bool cJSON_GetBoolValue(const cJSON *item, bool defaultValue)
{
    return cJSON_IsBool(item) ? (item->type == cJSON_True) : defaultValue;
}

int cJSON_GetIntValue(const cJSON *item, int defaultValue)
{
    return cJSON_IsNumber(item) ? item->valueint : defaultValue;
}

const char *cJSON_GetStringValue(const cJSON *item, const char *defaultValue)
{
    return cJSON_IsString(item) ? item->valuestring : defaultValue;
}

esp_err_t post_settings_json_handler_func(httpd_req_t *req)
{
    if (validate_auth(req) != ESP_OK)
    {
        httpd_resp_set_status(req, "401 Not authorized");
        httpd_resp_sendstr(req, "401 Not authorized");
        return ESP_OK;
    }

    char *buffer = (char *)malloc(2048);
    if (buffer == NULL)
        return ESP_FAIL;
    int len = receive_body(req, buffer, 2048);
    cJSON *root = (len > 0) ? cJSON_Parse(buffer) : NULL;
    free(buffer);

    if (root != NULL)
    {
        char *adminPassword = cJSON_GetStringValue(cJSON_GetObjectItem(root, "adminPassword"));

        char *hostname = cJSON_GetStringValue(cJSON_GetObjectItem(root, "hostname"));
        bool useDHCP = cJSON_GetBoolValue(cJSON_GetObjectItem(root, "useDHCP"));
        ip4_addr_t localIP = cJSON_GetIPAddrValue(cJSON_GetObjectItem(root, "localIP"));
        ip4_addr_t netmask = cJSON_GetIPAddrValue(cJSON_GetObjectItem(root, "netmask"));
        ip4_addr_t gateway = cJSON_GetIPAddrValue(cJSON_GetObjectItem(root, "gateway"));
        ip4_addr_t dns1 = cJSON_GetIPAddrValue(cJSON_GetObjectItem(root, "dns1"));
        ip4_addr_t dns2 = cJSON_GetIPAddrValue(cJSON_GetObjectItem(root, "dns2"));

        timesource_t timesource = (timesource_t)cJSON_GetIntValue(cJSON_GetObjectItem(root, "timesource"), (int)_settings->getTimesource());

        int dcfOffset = cJSON_GetIntValue(cJSON_GetObjectItem(root, "dcfOffset"), _settings->getDcfOffset());

        int gpsBaudrate = cJSON_GetIntValue(cJSON_GetObjectItem(root, "gpsBaudrate"), _settings->getGpsBaudrate());

        char *ntpServer = cJSON_GetStringValue(cJSON_GetObjectItem(root, "ntpServer"));

        int ledBrightness = cJSON_GetIntValue(cJSON_GetObjectItem(root, "ledBrightness"), _settings->getLEDBrightness());

        char before[512], after[512];
        restartRelevantSettings(before, sizeof(before));
        char oldRepo[65];
        strncpy(oldRepo, _settings->getUpdateRepo(), sizeof(oldRepo) - 1);
        oldRepo[sizeof(oldRepo) - 1] = 0;

        bool passwordChanged = adminPassword && strlen(adminPassword) > 0;
        if (passwordChanged)
        {
            _settings->setAdminPassword(adminPassword);
            renew_token();
        }

        _settings->setNetworkSettings(hostname, useDHCP, localIP, netmask, gateway, dns1, dns2);
        _settings->setTimesource(timesource);
        _settings->setDcfOffset(dcfOffset);
        _settings->setGpsBaudrate(gpsBaudrate);
        _settings->setNtpServer(ntpServer);
        _settings->setLEDBrightness(ledBrightness);

        // MQTT settings are optional, missing values keep the current configuration
        cJSON *mqttPassword = cJSON_GetObjectItem(root, "mqttPassword");
        _settings->setMqttSettings(
            cJSON_GetBoolValue(cJSON_GetObjectItem(root, "mqttEnabled"), _settings->getMqttEnabled()),
            cJSON_GetStringValue(cJSON_GetObjectItem(root, "mqttServer"), _settings->getMqttServer()),
            cJSON_GetIntValue(cJSON_GetObjectItem(root, "mqttPort"), _settings->getMqttPort()),
            cJSON_GetStringValue(cJSON_GetObjectItem(root, "mqttUser"), _settings->getMqttUser()),
            // an empty or missing password keeps the stored one, null clears it
            cJSON_IsNull(mqttPassword) ? "" : ((cJSON_IsString(mqttPassword) && strlen(mqttPassword->valuestring) > 0) ? mqttPassword->valuestring : NULL),
            cJSON_GetStringValue(cJSON_GetObjectItem(root, "mqttTopicPrefix"), _settings->getMqttTopicPrefix()),
            cJSON_GetIntValue(cJSON_GetObjectItem(root, "mqttInterval"), _settings->getMqttInterval()),
            cJSON_GetBoolValue(cJSON_GetObjectItem(root, "mqttHaDiscovery"), _settings->getMqttHaDiscovery()));
        _settings->setMqttCommands(cJSON_GetBoolValue(cJSON_GetObjectItem(root, "mqttCommands"), _settings->getMqttCommands()));

        _settings->setNetworkWatchdog(
            cJSON_GetBoolValue(cJSON_GetObjectItem(root, "networkWatchdog"), _settings->getNetworkWatchdogEnabled()),
            cJSON_GetIntValue(cJSON_GetObjectItem(root, "networkWatchdogTimeout"), _settings->getNetworkWatchdogTimeout()));

        _settings->setUpdateSettings(
            cJSON_GetStringValue(cJSON_GetObjectItem(root, "updateRepo"), _settings->getUpdateRepo()),
            cJSON_GetIntValue(cJSON_GetObjectItem(root, "updateInterval"), _settings->getUpdateInterval()),
            cJSON_GetBoolValue(cJSON_GetObjectItem(root, "updateAuto"), _settings->getUpdateAuto()));

        _settings->save();

        // applied immediately
        LED::setBrightness(_settings->getLEDBrightness());
        if (strcmp(oldRepo, _settings->getUpdateRepo()) != 0)
            _updateCheck->requestCheck();

        restartRelevantSettings(after, sizeof(after));
        bool restartRequired = strcmp(before, after) != 0;
        memset(before, 0, sizeof(before));
        memset(after, 0, sizeof(after));

        cJSON_Delete(root);

        httpd_resp_set_type(req, "application/json");
        root = cJSON_CreateObject();

        add_settings(root);
        cJSON_AddBoolToObject(root, "restartRequired", restartRequired);
        // keeps the client that changed the password logged in
        if (passwordChanged)
            add_session(root);

        const char *json = cJSON_Print(root);
        httpd_resp_sendstr(req, json);
        free((void *)json);
        cJSON_Delete(root);

        return ESP_OK;
    }

    return ESP_FAIL;
}

httpd_uri_t post_settings_json_handler = {
    .uri = "/settings.json",
    .method = HTTP_POST,
    .handler = post_settings_json_handler_func,
    .user_ctx = NULL};

#define REQUIRE_AUTH(req)                                \
    if (validate_auth(req) != ESP_OK)                    \
    {                                                    \
        httpd_resp_set_status(req, "401 Not authorized"); \
        httpd_resp_sendstr(req, "401 Not authorized");   \
        return ESP_OK;                                   \
    }

esp_err_t post_restart_handler_func(httpd_req_t *req)
{
    REQUIRE_AUTH(req);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, "{\"restarting\":true}");
    SystemControl::restart("webui");
    return ESP_OK;
}

httpd_uri_t post_restart_handler = {
    .uri = "/api/restart",
    .method = HTTP_POST,
    .handler = post_restart_handler_func,
    .user_ctx = NULL};

static void send_update_status(httpd_req_t *req, bool accepted)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "accepted", accepted);
    _updateCheck->addToJson(root);

    httpd_resp_set_type(req, "application/json");
    const char *json = cJSON_Print(root);
    httpd_resp_sendstr(req, json);
    free((void *)json);
    cJSON_Delete(root);
}

esp_err_t get_update_handler_func(httpd_req_t *req)
{
    REQUIRE_AUTH(req);
    send_update_status(req, true);
    return ESP_OK;
}

httpd_uri_t get_update_handler = {
    .uri = "/api/update",
    .method = HTTP_GET,
    .handler = get_update_handler_func,
    .user_ctx = NULL};

esp_err_t post_update_check_handler_func(httpd_req_t *req)
{
    REQUIRE_AUTH(req);
    _updateCheck->requestCheck();
    send_update_status(req, true);
    return ESP_OK;
}

httpd_uri_t post_update_check_handler = {
    .uri = "/api/update/check",
    .method = HTTP_POST,
    .handler = post_update_check_handler_func,
    .user_ctx = NULL};

// Body {"force": true} also installs an older or the same version
esp_err_t post_update_install_handler_func(httpd_req_t *req)
{
    REQUIRE_AUTH(req);

    bool force = false;
    char buffer[128];
    if (receive_body(req, buffer, sizeof(buffer)) > 0)
    {
        cJSON *root = cJSON_Parse(buffer);
        force = cJSON_GetBoolValue(cJSON_GetObjectItem(root, "force"), false);
        cJSON_Delete(root);
    }

    send_update_status(req, _updateCheck->requestInstall(force));
    return ESP_OK;
}

httpd_uri_t post_update_install_handler = {
    .uri = "/api/update/install",
    .method = HTTP_POST,
    .handler = post_update_install_handler_func,
    .user_ctx = NULL};

// The receive timeout of the HTTP server is 5 seconds, so an upload is given up after 30 seconds without data
#define OTA_MAX_RECV_TIMEOUTS 6

typedef struct
{
    httpd_req_t *req;
    const esp_partition_t *partition;
    esp_ota_handle_t handle;
    bool started;
    const char *error;
} ota_upload_t;

static int ota_upload_recv(void *ctx, char *buf, int len)
{
    int received = httpd_req_recv(((ota_upload_t *)ctx)->req, buf, len);
    return received == HTTPD_SOCK_ERR_TIMEOUT ? UPLOAD_RECV_TIMEOUT : received;
}

static bool ota_upload_write(void *ctx, const char *data, int len)
{
    ota_upload_t *upload = (ota_upload_t *)ctx;

    if (!upload->started)
    {
        ESP_LOGW(TAG, "Begin OTA Update to partition %s, File Size: %d", upload->partition->label, upload->req->content_len);
        _statusLED->setState(LED_STATE_BLINK_FAST);

        if (esp_ota_begin(upload->partition, OTA_SIZE_UNKNOWN, &upload->handle) != ESP_OK)
        {
            upload->error = "Could not start OTA";
            return false;
        }
        upload->started = true;
    }

    if (esp_ota_write(upload->handle, data, len) != ESP_OK)
    {
        upload->error = "Error writing OTA";
        return false;
    }
    return true;
}

static esp_err_t ota_upload_failed(httpd_req_t *req, httpd_err_code_t code, const char *error)
{
    ESP_LOGE(TAG, "Firmware upload failed: %s", error);
    _statusLED->setState(LED_STATE_OFF);
    httpd_resp_send_err(req, code, error);
    // closes the connection, the rest of the upload is not read
    return ESP_FAIL;
}

esp_err_t post_ota_update_handler_func(httpd_req_t *req)
{
    if (validate_auth(req) != ESP_OK)
    {
        httpd_resp_set_status(req, "401 Not authorized");
        httpd_resp_sendstr(req, "401 Not authorized");
        return ESP_OK;
    }

    char ota_buff[1024];
    ota_upload_t upload = {};
    upload.req = req;
    upload.partition = esp_ota_get_next_update_partition(NULL);

    if (upload.partition == NULL)
        return ota_upload_failed(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not start OTA");

    // The body is a bit larger than the image, an image that is only slightly too large fails while writing
    if (req->content_len > upload.partition->size + sizeof(ota_buff))
        return ota_upload_failed(req, HTTPD_400_BAD_REQUEST, "Firmware does not fit into the update partition");

    upload_result_t result = receiveUpload(ota_upload_recv, ota_upload_write, &upload, req->content_len,
                                           ota_buff, sizeof(ota_buff), OTA_MAX_RECV_TIMEOUTS);
    if (result != UPLOAD_OK)
    {
        if (upload.started)
            esp_ota_abort(upload.handle);

        switch (result)
        {
        case UPLOAD_BAD_REQUEST:
            return ota_upload_failed(req, HTTPD_400_BAD_REQUEST, "Not a valid firmware upload");
        case UPLOAD_TIMEOUT:
            return ota_upload_failed(req, HTTPD_408_REQ_TIMEOUT, "Timeout while receiving the firmware");
        case UPLOAD_WRITE_ERROR:
            return ota_upload_failed(req, HTTPD_500_INTERNAL_SERVER_ERROR, upload.error);
        default:
            return ota_upload_failed(req, HTTPD_400_BAD_REQUEST, "Firmware upload incomplete");
        }
    }

    // esp_ota_end releases the handle even if it fails, so there is nothing to abort afterwards
    if (esp_ota_end(upload.handle) != ESP_OK)
        return ota_upload_failed(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Firmware image is corrupt");
    if (esp_ota_set_boot_partition(upload.partition) != ESP_OK)
        return ota_upload_failed(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not activate the new firmware");

    ESP_LOGI(TAG, "OTA finished, please restart to activate new firmware.");
    httpd_resp_sendstr(req, "Firmware update completed, please restart to activate new firmware.");

    _statusLED->setState(LED_STATE_OFF);
    return ESP_OK;
}

httpd_uri_t post_ota_update_handler = {
    .uri = "/ota_update",
    .method = HTTP_POST,
    .handler = post_ota_update_handler_func,
    .user_ctx = NULL};

WebUI::WebUI(Settings *settings, LED *statusLED, SysInfo *sysInfo, UpdateCheck *updateCheck, Ethernet *ethernet, RawUartUdpListener *rawUartUdpListener, RadioModuleConnector *radioModuleConnector, RadioModuleDetector *radioModuleDetector, DeviceStatus *deviceStatus)
{
    _deviceStatus = deviceStatus;
    _settings = settings;
    _statusLED = statusLED;
    _sysInfo = sysInfo;
    _ethernet = ethernet;
    _updateCheck = updateCheck;
    _rawUartUdpListener = rawUartUdpListener;
    _radioModuleConnector = radioModuleConnector;
    _radioModuleDetector = radioModuleDetector;

    renew_token();
}

void WebUI::start()
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;
    config.max_uri_handlers = 20;
    config.stack_size = 6144;
    config.uri_match_fn = httpd_uri_match_wildcard;

    _httpd_handle = NULL;

    if (httpd_start(&_httpd_handle, &config) == ESP_OK)
    {
        httpd_register_uri_handler(_httpd_handle, &post_login_json_handler);
        httpd_register_uri_handler(_httpd_handle, &get_sysinfo_json_handler);
        httpd_register_uri_handler(_httpd_handle, &get_api_status_handler);
        httpd_register_uri_handler(_httpd_handle, &get_settings_json_handler);
        httpd_register_uri_handler(_httpd_handle, &post_settings_json_handler);
        httpd_register_uri_handler(_httpd_handle, &post_ota_update_handler);
        httpd_register_uri_handler(_httpd_handle, &post_restart_handler);
        httpd_register_uri_handler(_httpd_handle, &get_update_handler);
        httpd_register_uri_handler(_httpd_handle, &post_update_check_handler);
        httpd_register_uri_handler(_httpd_handle, &post_update_install_handler);

        httpd_register_uri_handler(_httpd_handle, &main_1e43358e_js_gz_handler);
        httpd_register_uri_handler(_httpd_handle, &main_1e43358e_css_gz_handler);
        httpd_register_uri_handler(_httpd_handle, &favicon_26242483_ico_gz_handler);
        httpd_register_uri_handler(_httpd_handle, &index_html_gz_handler);
    }
}

void WebUI::stop()
{
    httpd_stop(_httpd_handle);
}