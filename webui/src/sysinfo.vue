<template>
  <ui-card :title="$t('title')">
    <ui-alert variant="warning" :show="$store.state.sysInfo.ccuRestartRequired">{{ $t('ccuRestartRequired') }}</ui-alert>
    <form @submit.prevent>
      <ui-form-group :label="$t('serial')">
        <ui-input type="text" :model-value="$store.state.sysInfo.serial" disabled></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('cpuUsage')">
        <div class="progress form-control p-0" style="height: 2.25rem">
          <div
            class="progress-bar"
            role="progressbar"
            aria-valuemin="0"
            aria-valuemax="100"
            :aria-valuenow="Math.round($store.state.sysInfo.cpuUsage)"
            :style="{ width: $store.state.sysInfo.cpuUsage + '%' }"
          >
            <span class="justify-content-center d-flex position-absolute w-100 text-dark">{{ $store.state.sysInfo.cpuUsage.toFixed(2) }}%</span>
          </div>
        </div>
      </ui-form-group>
      <ui-form-group :label="$t('memoryUsage')">
        <div class="progress form-control p-0" style="height: 2.25rem">
          <div
            class="progress-bar"
            role="progressbar"
            aria-valuemin="0"
            aria-valuemax="100"
            :aria-valuenow="Math.round($store.state.sysInfo.memoryUsage)"
            :style="{ width: $store.state.sysInfo.memoryUsage + '%' }"
          >
            <span class="justify-content-center d-flex position-absolute w-100 text-dark">{{ $store.state.sysInfo.memoryUsage.toFixed(2) }}%</span>
          </div>
        </div>
      </ui-form-group>
      <ui-form-group :label="$t('rawUartRemoteAddress')">
        <ui-input type="text" :model-value="$store.state.sysInfo.rawUartRemoteAddress" disabled></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('resetReason')">
        <ui-input type="text" :model-value="resetReasonText" disabled></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('radioModuleType')">
        <ui-input type="text" :model-value="$store.state.sysInfo.radioModuleType" disabled></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('radioModuleSerial')">
        <ui-input type="text" :model-value="$store.state.sysInfo.radioModuleSerial" disabled></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('radioModuleBidCosRadioMAC')">
        <ui-input type="text" :model-value="$store.state.sysInfo.radioModuleBidCosRadioMAC" disabled></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('radioModuleHmIPRadioMAC')">
        <ui-input type="text" :model-value="$store.state.sysInfo.radioModuleHmIPRadioMAC" disabled></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('radioModuleSGTIN')">
        <ui-input type="text" :model-value="$store.state.sysInfo.radioModuleSGTIN" disabled></ui-input>
      </ui-form-group>
    </form>
  </ui-card>
</template>

<script>
export default {
  name: "SysInfo",
  data() {
    return {};
  },
  created() {
    var self = this;
    this.updateTimer = setInterval(() => {
      self.$store.dispatch("sysInfo/update");
    }, 1000);
  },
  beforeUnmount() {
    clearInterval(this.updateTimer);
  },
  computed: {
    resetReasonText() {
      var reason = this.$store.state.sysInfo.resetReason;
      if (!reason) return "";
      // $t returns the key if there is no text for it
      var key = "resetReasons." + reason;
      var text = this.$t(key);
      return text == key ? reason : text;
    }
  },
  i18n: {
    messages: {
      de: {
        title: "Systeminformationen",
        serial: "Seriennummer",
        cpuUsage: "CPU Auslastung",
        memoryUsage: "Speicherauslastung",
        rawUartRemoteAddress: "Verbunden mit",
        radioModuleType: "Funkmodultyp",
        radioModuleSerial: "Seriennummer",
        radioModuleBidCosRadioMAC: "Funkadresse (BidCos)",
        radioModuleHmIPRadioMAC: "Funkadresse (HmIP)",
        radioModuleSGTIN: "SGTIN",
        ccuRestartRequired:
          "Die CCU versucht sich mit einer alten Verbindung neu zu verbinden (z.B. nach einem Stromausfall dieser Platine). Bitte die CCU Software neu starten.",
        resetReason: "Letzter Neustart",
        resetReasons: {
          power_on: "Einschalten / Stromausfall",
          brownout: "Unterspannung",
          task_watchdog: "Watchdog (System hing)",
          watchdog: "Watchdog",
          panic: "Absturz",
          webui: "Über die Weboberfläche",
          mqtt: "Über MQTT",
          update: "Firmware Update",
          rollback: "Update zurückgerollt",
          network_watchdog: "Netzwerk-Watchdog",
          software: "Software",
          other: "Sonstiges"
        }
      },
      en: {
        title: "System information",
        serial: "Serial number",
        cpuUsage: "CPU usage",
        memoryUsage: "Memory usage",
        rawUartRemoteAddress: "Connected with",
        radioModuleType: "Radio module type",
        radioModuleSerial: "Serial number",
        radioModuleBidCosRadioMAC: "Radio address (BidCos)",
        radioModuleHmIPRadioMAC: "Radio address (HmIP)",
        radioModuleSGTIN: "SGTIN",
        ccuRestartRequired:
          "The CCU tries to resume an old connection (e.g. after a power loss of this board). Please restart the CCU software.",
        resetReason: "Last restart",
        resetReasons: {
          power_on: "Power on / power loss",
          brownout: "Brownout",
          task_watchdog: "Watchdog (system hung)",
          watchdog: "Watchdog",
          panic: "Crash",
          webui: "Via web interface",
          mqtt: "Via MQTT",
          update: "Firmware update",
          rollback: "Update rolled back",
          network_watchdog: "Network watchdog",
          software: "Software",
          other: "Other"
        }
      }
    }
  }
};
</script>
