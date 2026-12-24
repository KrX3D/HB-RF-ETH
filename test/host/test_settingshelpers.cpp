// Host unit test for include/settingshelpers.h
// Build and run: test/host/run.sh
#include <stdio.h>
#include <assert.h>
#include "settingshelpers.h"

#define IP(a, b, c, d) (((uint32_t)(a) << 24) | ((b) << 16) | ((c) << 8) | (d))

static settings_values_t values;
static cJSON *root;

static void setDefaults(bool useDHCP)
{
    values = {};
    values.hostname = "HB-RF-ETH-123456";
    values.useDHCP = useDHCP;
    if (!useDHCP)
    {
        values.localIP = IP(192, 0, 2, 10);
        values.netmask = IP(255, 255, 255, 0);
        values.gateway = values.dns1 = IP(192, 0, 2, 1);
    }
    values.dcfOffset = 40000;
    values.gpsBaudrate = 9600;
    values.ntpServer = "pool.ntp.org";
    values.ledBrightness = 100;
    values.mqttServer = values.mqttUser = values.mqttTopicPrefix = "";
    values.mqttPort = 1883;
    values.mqttInterval = 60;
    values.networkWatchdogTimeout = 10;
    values.updateRepo = "owner/name";
    values.updateInterval = 8;
}

// returns the invalid field, or "" if the request is accepted
static const char *apply(const char *json)
{
    settings_error_t error = {};
    cJSON_Delete(root);
    root = cJSON_Parse(json);
    assert(cJSON_IsObject(root));
    if (readSettingsJson(root, &values, &error))
        return "";
    assert(error.message != NULL);
    return error.field;
}

static void expect(bool useDHCP, const char *json, const char *field)
{
    setDefaults(useDHCP);
    const char *actual = apply(json);
    if (strcmp(actual, field) != 0)
    {
        printf("%s: expected '%s', got '%s'\n", json, field, actual);
        assert(false);
    }
}

int main()
{
    // missing fields keep the current values
    expect(true, "{}", "");
    assert(values.useDHCP && strcmp(values.hostname, "HB-RF-ETH-123456") == 0 && strcmp(values.ntpServer, "pool.ntp.org") == 0);
    assert(values.adminPassword == NULL && values.mqttPassword == NULL);
    expect(false, "{\"ledBrightness\":50}", "");
    assert(values.ledBrightness == 50 && !values.useDHCP && values.localIP == IP(192, 0, 2, 10) && values.dcfOffset == 40000);
    expect(true, "{\"hostname\":null,\"useDHCP\":null,\"localIP\":null,\"mqttPort\":\"\",\"dcfOffset\":\"\"}", "");
    assert(values.hostname != NULL && values.useDHCP && values.mqttPort == 1883 && values.dcfOffset == 40000);

    // passwords: empty keeps, null clears only the MQTT password
    expect(true, "{\"adminPassword\":\"\",\"mqttPassword\":\"\"}", "");
    assert(values.adminPassword == NULL && values.mqttPassword == NULL);
    expect(true, "{\"adminPassword\":null,\"mqttPassword\":null}", "");
    assert(values.adminPassword == NULL && strcmp(values.mqttPassword, "") == 0);
    expect(true, "{\"adminPassword\":\"secret\",\"mqttPassword\":\"x\"}", "");
    assert(strcmp(values.adminPassword, "secret") == 0 && strcmp(values.mqttPassword, "x") == 0);
    expect(true, "{\"adminPassword\":\"abcd\"}", "adminPassword");
    expect(true, "{\"adminPassword\":\"123456789012345678901234567890123\"}", "adminPassword");

    // strings
    expect(true, "{\"hostname\":\"12345678901234567890123456789012\"}", "");
    expect(true, "{\"hostname\":\"123456789012345678901234567890123\"}", "hostname");
    expect(true, "{\"hostname\":\"\"}", "hostname");
    expect(true, "{\"hostname\":\"a b\"}", "hostname");
    expect(true, "{\"hostname\":5}", "hostname");
    expect(true, "{\"ntpServer\":\"192.0.2.1\"}", "");
    expect(true, "{\"ntpServer\":\"\"}", "ntpServer");
    expect(true, "{\"ntpServer\":\"\",\"timesource\":2}", "");
    expect(true, "{\"ntpServer\":\"a..b\"}", "ntpServer");
    expect(true, "{\"ntpServer\":\"a.\"}", "ntpServer");
    expect(true, "{\"mqttServer\":\"mqtt://x\"}", "mqttServer");
    expect(true, "{\"mqttTopicPrefix\":\"a/#\"}", "mqttTopicPrefix");
    expect(true, "{\"mqttTopicPrefix\":\"home/hb\"}", "");
    expect(true, "{\"updateRepo\":\"a/b/c\"}", "updateRepo");
    expect(true, "{\"updateRepo\":\"/b\"}", "updateRepo");
    expect(true, "{\"updateRepo\":\"KrX3D/HB-RF-ETH\"}", "");

    // numbers and booleans
    expect(true, "{\"ledBrightness\":0}", "");
    expect(true, "{\"ledBrightness\":101}", "ledBrightness");
    expect(true, "{\"ledBrightness\":-1}", "ledBrightness");
    expect(true, "{\"ledBrightness\":1.5}", "ledBrightness");
    expect(true, "{\"ledBrightness\":1e999}", "ledBrightness");
    expect(true, "{\"ledBrightness\":\"50\"}", "ledBrightness");
    expect(true, "{\"gpsBaudrate\":115200}", "");
    expect(true, "{\"gpsBaudrate\":0}", "gpsBaudrate");
    expect(true, "{\"gpsBaudrate\":9601}", "gpsBaudrate");
    expect(true, "{\"timesource\":3}", "timesource");
    expect(true, "{\"dcfOffset\":1000000}", "dcfOffset");
    expect(true, "{\"mqttPort\":0}", "mqttPort");
    expect(true, "{\"mqttInterval\":4}", "mqttInterval");
    expect(true, "{\"networkWatchdogTimeout\":1}", "networkWatchdogTimeout");
    expect(true, "{\"updateInterval\":169}", "updateInterval");
    expect(true, "{\"useDHCP\":0}", "useDHCP");

    // addresses
    uint32_t address;
    assert(parseIPv4("192.0.2.1", &address) && address == IP(192, 0, 2, 1));
    const char *invalid[] = {"", "10", "0x7f.0.0.1", "1.2.3", "1.2.3.4.5", "1.2.3.256", "1.2.3.4 ", "1..2.3", "1.2.3.0004"};
    for (const char *str : invalid)
        assert(!parseIPv4(str, &address));
    expect(true, "{\"localIP\":\"abc\"}", "localIP");
    expect(true, "{\"localIP\":\"\",\"netmask\":\"\",\"gateway\":\"\",\"dns1\":\"\",\"dns2\":\"\"}", "");

    // static configuration
    expect(true, "{\"useDHCP\":false}", "netmask");
    expect(true, "{\"useDHCP\":false,\"localIP\":\"192.0.2.5\",\"netmask\":\"255.255.255.0\",\"gateway\":\"192.0.2.1\",\"dns1\":\"192.0.2.1\"}", "");
    assert(!values.useDHCP && values.localIP == IP(192, 0, 2, 5));
    expect(false, "{\"useDHCP\":true}", "");
    expect(false, "{\"dns2\":\"198.51.100.1\"}", "");
    expect(false, "{\"localIP\":\"\"}", "localIP");
    expect(false, "{\"localIP\":\"192.0.2.0\"}", "localIP");
    expect(false, "{\"localIP\":\"192.0.2.255\"}", "localIP");
    expect(false, "{\"localIP\":\"127.0.0.1\"}", "localIP");
    expect(false, "{\"localIP\":\"198.51.100.5\"}", "gateway");
    expect(false, "{\"netmask\":\"255.0.255.0\"}", "netmask");
    expect(false, "{\"netmask\":\"0.0.0.0\"}", "netmask");
    expect(false, "{\"gateway\":\"198.51.100.1\"}", "gateway");
    expect(false, "{\"dns1\":\"\"}", "dns1");
    expect(false, "{\"dns2\":\"255.255.255.255\"}", "dns2");

    // an unusual stored configuration does not block other settings, not even if it is sent again
    setDefaults(false);
    values.gateway = IP(198, 51, 100, 1);
    assert(strcmp(apply("{\"ledBrightness\":10,\"useDHCP\":false,\"gateway\":\"198.51.100.1\"}"), "") == 0);
    assert(values.ledBrightness == 10);

    // complete request as sent by the web UI
    expect(false, "{\"adminPassword\":\"\",\"hostname\":\"hb\",\"useDHCP\":false,\"localIP\":\"192.0.2.10\",\"netmask\":\"255.255.255.0\",\"gateway\":\"192.0.2.1\",\"dns1\":\"192.0.2.1\",\"dns2\":\"\",\"timesource\":0,\"dcfOffset\":0,\"gpsBaudrate\":9600,\"ntpServer\":\"pool.ntp.org\",\"ledBrightness\":100,\"mqttEnabled\":false,\"mqttServer\":\"\",\"mqttPort\":1883,\"mqttUser\":\"\",\"mqttPassword\":\"\",\"mqttTopicPrefix\":\"\",\"mqttInterval\":60,\"mqttHaDiscovery\":true,\"mqttCommands\":true,\"networkWatchdog\":false,\"networkWatchdogTimeout\":10,\"updateRepo\":\"alexreinert/HB-RF-ETH\",\"updateInterval\":8,\"updateAuto\":false}", "");
    assert(values.adminPassword == NULL && values.mqttPassword == NULL && strcmp(values.hostname, "hb") == 0);

    cJSON_Delete(root);
    printf("all settingshelpers tests passed\n");
    return 0;
}
