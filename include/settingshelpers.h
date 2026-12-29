/* 
 *  settingshelpers.h is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
 *  
 *  Copyright 2026 HB-RF-ETH contributors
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

#pragma once

// Validation of POST /settings.json, kept free of ESP-IDF dependencies
// (except cJSON) so it can be unit tested on the host, see test/host.

#include <ctype.h>
#include <stdint.h>
#include <string.h>
#include "cJSON.h"

// All settings of a request. Filled with the current values first, so missing
// fields keep them. Strings point into the request JSON or the current settings.
typedef struct
{
    const char *adminPassword; // NULL: keep the stored one
    const char *hostname;
    bool useDHCP;
    // IPv4 addresses in host byte order, 0 if not set
    uint32_t localIP;
    uint32_t netmask;
    uint32_t gateway;
    uint32_t dns1;
    uint32_t dns2;
    int timesource; // timesource_t
    int dcfOffset;
    int gpsBaudrate;
    const char *ntpServer;
    int ledBrightness;
    bool mqttEnabled;
    const char *mqttServer;
    int mqttPort;
    const char *mqttUser;
    const char *mqttPassword; // NULL: keep the stored one
    const char *mqttTopicPrefix;
    int mqttInterval;
    bool mqttHaDiscovery;
    bool mqttCommands;
    bool networkWatchdog;
    int networkWatchdogTimeout;
    const char *updateRepo;
    int updateInterval;
    bool updateAuto;
} settings_values_t;

typedef struct
{
    const char *field;   // name of the first invalid field
    const char *message; // English description of what is allowed
} settings_error_t;

static inline bool settingsFail(settings_error_t *error, const char *field, const char *message)
{
    error->field = field;
    error->message = message;
    return false;
}

// Missing and null fields keep the current value
static inline const cJSON *settingsItem(const cJSON *root, const char *name)
{
    const cJSON *item = cJSON_GetObjectItem(root, name);
    return cJSON_IsNull(item) ? NULL : item;
}

static inline bool readBoolSetting(const cJSON *root, const char *name, bool *value, settings_error_t *error)
{
    const cJSON *item = settingsItem(root, name);
    if (item == NULL)
        return true;
    if (!cJSON_IsBool(item))
        return settingsFail(error, name, "must be true or false");
    *value = cJSON_IsTrue(item);
    return true;
}

static inline bool readIntSetting(const cJSON *root, const char *name, int min, int max, const char *message,
                                  int *value, settings_error_t *error)
{
    const cJSON *item = settingsItem(root, name);
    // the web UI sends an empty string for a cleared number input
    if (item == NULL || (cJSON_IsString(item) && item->valuestring[0] == 0))
        return true;
    if (!cJSON_IsNumber(item) || !(item->valuedouble >= min && item->valuedouble <= max) ||
        item->valuedouble != (double)(int)item->valuedouble)
        return settingsFail(error, name, message);
    *value = (int)item->valuedouble;
    return true;
}

static inline bool readStringSetting(const cJSON *root, const char *name, bool (*isValid)(const char *), const char *message,
                                     const char **value, settings_error_t *error)
{
    const cJSON *item = settingsItem(root, name);
    if (item == NULL)
        return true;
    if (!cJSON_IsString(item) || !isValid(item->valuestring))
        return settingsFail(error, name, message);
    *value = item->valuestring;
    return true;
}

// Strict dotted quad. lwIP's ip4addr_aton also accepts "10", hex and octal.
static inline bool parseIPv4(const char *str, uint32_t *address)
{
    uint32_t result = 0;
    for (int i = 0; i < 4; i++)
    {
        if (i > 0 && *str++ != '.')
            return false;
        int value = 0, digits = 0;
        while (isdigit((unsigned char)*str))
        {
            value = value * 10 + (*str++ - '0');
            if (++digits > 3)
                return false;
        }
        if (digits == 0 || value > 255)
            return false;
        result = (result << 8) | (uint32_t)value;
    }
    *address = result;
    return *str == 0;
}

// An empty string clears the address
static inline bool readIPSetting(const cJSON *root, const char *name, uint32_t *value, settings_error_t *error)
{
    const cJSON *item = settingsItem(root, name);
    if (item == NULL)
        return true;
    uint32_t address = 0;
    if (!cJSON_IsString(item) || (item->valuestring[0] != 0 && !parseIPv4(item->valuestring, &address)))
        return settingsFail(error, name, "must be an IPv4 address");
    *value = address;
    return true;
}

// Empty keeps the stored password
static inline bool isValidAdminPassword(const char *str)
{
    size_t len = strlen(str);
    return len == 0 || (len >= 5 && len <= 32);
}

static inline bool isValidHostname(const char *str)
{
    size_t len = strlen(str);
    for (const char *c = str; *c; c++)
    {
        if (!isalnum((unsigned char)*c) && *c != '-' && *c != '_')
            return false;
    }
    return len >= 1 && len <= 32;
}

// Host name or IPv4 address, or empty
static inline bool isValidServer(const char *str)
{
    size_t len = strlen(str), label = 0;
    if (len == 0)
        return true;
    for (const char *c = str; *c; c++)
    {
        if (*c == '.')
        {
            if (label == 0)
                return false;
            label = 0;
        }
        else if ((!isalnum((unsigned char)*c) && *c != '-' && *c != '_') || ++label > 63)
            return false;
    }
    return label > 0 && len <= 64;
}

static inline bool isValidCredential(const char *str)
{
    return strlen(str) <= 64;
}

static inline bool isValidTopicPrefix(const char *str)
{
    for (const char *c = str; *c; c++)
    {
        if (*c == '#' || *c == '+' || isspace((unsigned char)*c))
            return false;
    }
    return strlen(str) <= 64;
}

// "owner/name" with the characters GitHub allows
static inline bool isValidRepo(const char *str)
{
    const char *slash = strchr(str, '/');
    if (slash == NULL || slash == str || slash[1] == 0 || strchr(slash + 1, '/') != NULL)
        return false;
    for (const char *c = str; *c; c++)
    {
        if (!isalnum((unsigned char)*c) && *c != '-' && *c != '_' && *c != '.' && *c != '/')
            return false;
    }
    return strlen(str) <= 64;
}

static inline bool isValidGpsBaudrate(int baud)
{
    return baud == 4800 || baud == 9600 || baud == 19200 || baud == 38400 || baud == 57600 || baud == 115200;
}

// Not 0.0.0.0/8, loopback, multicast, reserved or broadcast
static inline bool isUnicastIPv4(uint32_t address)
{
    uint32_t first = address >> 24;
    return first != 0 && first != 127 && first < 224;
}

// Not the network or broadcast address of its subnet (a /31 has neither)
static inline bool isHostInSubnet(uint32_t address, uint32_t netmask)
{
    uint32_t hostMask = ~netmask, host = address & hostMask;
    return isUnicastIPv4(address) && (hostMask <= 1 || (host != 0 && host != hostMask));
}

// A static configuration must leave the board reachable
static inline bool checkStaticNetwork(const settings_values_t *values, settings_error_t *error)
{
    uint32_t hostMask = ~values->netmask;
    if (values->netmask == 0 || (hostMask & (hostMask + 1)) != 0)
        return settingsFail(error, "netmask", "must be a valid netmask if DHCP is off");
    if (!isHostInSubnet(values->localIP, values->netmask))
        return settingsFail(error, "localIP", "must be a usable host address if DHCP is off");
    if (!isHostInSubnet(values->gateway, values->netmask) ||
        (values->gateway & values->netmask) != (values->localIP & values->netmask))
        return settingsFail(error, "gateway", "must be a host address in the subnet of localIP if DHCP is off");
    if (!isUnicastIPv4(values->dns1))
        return settingsFail(error, "dns1", "must be a usable address if DHCP is off");
    if (values->dns2 != 0 && !isUnicastIPv4(values->dns2))
        return settingsFail(error, "dns2", "must be empty or a usable address");
    return true;
}

// Applies the fields of a request to values, which must hold the current settings.
// Returns false and sets error if a field is invalid; values must not be used then.
static inline bool readSettingsJson(const cJSON *root, settings_values_t *values, settings_error_t *error)
{
    const settings_values_t old = *values;

    if (!readStringSetting(root, "adminPassword", isValidAdminPassword, "must have 5 to 32 bytes", &values->adminPassword, error) ||
        !readStringSetting(root, "hostname", isValidHostname, "must have 1 to 32 letters, digits, - or _", &values->hostname, error) ||
        !readBoolSetting(root, "useDHCP", &values->useDHCP, error) ||
        !readIPSetting(root, "localIP", &values->localIP, error) ||
        !readIPSetting(root, "netmask", &values->netmask, error) ||
        !readIPSetting(root, "gateway", &values->gateway, error) ||
        !readIPSetting(root, "dns1", &values->dns1, error) ||
        !readIPSetting(root, "dns2", &values->dns2, error) ||
        !readIntSetting(root, "timesource", 0, 2, "must be 0 (NTP), 1 (DCF) or 2 (GPS)", &values->timesource, error) ||
        !readIntSetting(root, "dcfOffset", 0, 999999, "must be 0 to 999999", &values->dcfOffset, error) ||
        !readIntSetting(root, "gpsBaudrate", 4800, 115200, "must be 4800 to 115200", &values->gpsBaudrate, error) ||
        !readStringSetting(root, "ntpServer", isValidServer, "must be a host name or IPv4 address with up to 64 characters", &values->ntpServer, error) ||
        !readIntSetting(root, "ledBrightness", 0, 100, "must be 0 to 100", &values->ledBrightness, error) ||
        !readBoolSetting(root, "mqttEnabled", &values->mqttEnabled, error) ||
        !readStringSetting(root, "mqttServer", isValidServer, "must be a host name or IPv4 address with up to 64 characters", &values->mqttServer, error) ||
        !readIntSetting(root, "mqttPort", 1, 65535, "must be 1 to 65535", &values->mqttPort, error) ||
        !readStringSetting(root, "mqttUser", isValidCredential, "must have up to 64 bytes", &values->mqttUser, error) ||
        !readStringSetting(root, "mqttPassword", isValidCredential, "must have up to 64 bytes", &values->mqttPassword, error) ||
        !readStringSetting(root, "mqttTopicPrefix", isValidTopicPrefix, "must have up to 64 bytes without #, + or spaces", &values->mqttTopicPrefix, error) ||
        !readIntSetting(root, "mqttInterval", 5, 3600, "must be 5 to 3600", &values->mqttInterval, error) ||
        !readBoolSetting(root, "mqttHaDiscovery", &values->mqttHaDiscovery, error) ||
        !readBoolSetting(root, "mqttCommands", &values->mqttCommands, error) ||
        !readBoolSetting(root, "networkWatchdog", &values->networkWatchdog, error) ||
        !readIntSetting(root, "networkWatchdogTimeout", 2, 1440, "must be 2 to 1440", &values->networkWatchdogTimeout, error) ||
        !readStringSetting(root, "updateRepo", isValidRepo, "must be owner/name with up to 64 characters", &values->updateRepo, error) ||
        !readIntSetting(root, "updateInterval", 1, 168, "must be 1 to 168", &values->updateInterval, error) ||
        !readBoolSetting(root, "updateAuto", &values->updateAuto, error))
        return false;

    if (values->gpsBaudrate != old.gpsBaudrate && !isValidGpsBaudrate(values->gpsBaudrate))
        return settingsFail(error, "gpsBaudrate", "must be 4800, 9600, 19200, 38400, 57600 or 115200");

    // An empty password keeps the stored one, null clears the MQTT password
    if (values->adminPassword != NULL && values->adminPassword[0] == 0)
        values->adminPassword = NULL;
    if (values->mqttPassword != NULL && values->mqttPassword[0] == 0)
        values->mqttPassword = NULL;
    if (cJSON_IsNull(cJSON_GetObjectItem(root, "mqttPassword")))
        values->mqttPassword = "";

    // Combinations are only checked if they change, so an unusual configuration
    // that already works does not block saving unrelated settings.
    bool networkChanged = values->useDHCP != old.useDHCP || values->localIP != old.localIP || values->netmask != old.netmask ||
                          values->gateway != old.gateway || values->dns1 != old.dns1 || values->dns2 != old.dns2;
    if (networkChanged && !values->useDHCP && !checkStaticNetwork(values, error))
        return false;

    bool ntpChanged = values->timesource != old.timesource || strcmp(values->ntpServer, old.ntpServer) != 0;
    if (ntpChanged && values->timesource == 0 && values->ntpServer[0] == 0)
        return settingsFail(error, "ntpServer", "must not be empty if the time source is NTP");

    return true;
}
