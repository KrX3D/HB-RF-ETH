<template>
  <ui-card :title="$t('title')">
    <form @submit.prevent>
      <ui-form-group :label="$t('changePassword')">
        <ui-input
          type="password"
          v-model="v$.adminPassword.$model"
          :invalid="v$.adminPassword.$error"
        ></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('repeatPassword')">
        <ui-input
          type="password"
          v-model="v$.adminPasswordRepeat.$model"
          :invalid="v$.adminPasswordRepeat.$error"
        ></ui-input>
      </ui-form-group>
      <hr />
      <ui-form-group :label="$t('hostname')">
        <ui-input
          type="text"
          v-model="v$.hostname.$model"
          :invalid="v$.hostname.$error"
        ></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('dhcp')">
        <ui-radio-group v-model="useDHCP" :options="onOff"></ui-radio-group>
      </ui-form-group>
      <ui-form-group :label="$t('ipAddress')" v-if="!useDHCP">
        <ui-input
          type="text"
          v-model="v$.localIP.$model"
          :invalid="v$.localIP.$error"
        ></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('netmask')" v-if="!useDHCP">
        <ui-input
          type="text"
          v-model="v$.netmask.$model"
          :invalid="v$.netmask.$error"
        ></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('gateway')" v-if="!useDHCP">
        <ui-input
          type="text"
          v-model="v$.gateway.$model"
          :invalid="v$.gateway.$error"
        ></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('dns1')" v-if="!useDHCP">
        <ui-input type="text" v-model="v$.dns1.$model" :invalid="v$.dns1.$error"></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('dns2')" v-if="!useDHCP">
        <ui-input type="text" v-model="v$.dns2.$model" :invalid="v$.dns2.$error"></ui-input>
      </ui-form-group>
      <hr />
      <ui-form-group :label="$t('timesource')">
        <ui-radio-group v-model="timesource" :options="timesources"></ui-radio-group>
      </ui-form-group>
      <ui-form-group :label="$t('ntpServer')" v-if="isNtpActivated">
        <ui-input
          type="text"
          v-model="v$.ntpServer.$model"
          :invalid="v$.ntpServer.$error"
        ></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('dcfOffset')" v-if="isDcfActivated">
        <div class="input-group">
          <ui-input
            type="number"
            v-model="v$.dcfOffset.$model"
            min="0"
            :invalid="v$.dcfOffset.$error"
          ></ui-input>
          <div class="input-group-append">
            <div class="input-group-text">µs</div>
          </div>
        </div>
      </ui-form-group>
      <ui-form-group :label="$t('gpsBaudrate')" v-if="isGpsActivated">
        <select class="custom-select" v-model="gpsBaudrate">
          <option :value="4800">4800</option>
          <option :value="9600">9600</option>
          <option :value="19200">19200</option>
          <option :value="38400">38400</option>
          <option :value="57600">57600</option>
          <option :value="115200">115200</option>
        </select>
      </ui-form-group>
      <hr />
      <ui-form-group :label="$t('ledBrightness')" :description="$t('ledBrightnessHint')">
        <div class="input-group">
          <ui-input
            type="number"
            v-model="v$.ledBrightness.$model"
            min="0"
            max="100"
            step="5"
            :invalid="v$.ledBrightness.$error"
          ></ui-input>
          <div class="input-group-append">
            <div class="input-group-text">%</div>
          </div>
        </div>
      </ui-form-group>
      <hr />
      <ui-form-group :label="$t('mqtt')">
        <ui-radio-group v-model="mqttEnabled" :options="onOff"></ui-radio-group>
      </ui-form-group>
      <ui-form-group :label="$t('mqttServer')" v-if="mqttEnabled">
        <ui-input
          type="text"
          v-model="v$.mqttServer.$model"
          :invalid="v$.mqttServer.$error"
        ></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('mqttPort')" v-if="mqttEnabled">
        <ui-input
          type="number"
          v-model="v$.mqttPort.$model"
          min="1"
          max="65535"
          :invalid="v$.mqttPort.$error"
        ></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('mqttUser')" v-if="mqttEnabled">
        <ui-input
          type="text"
          v-model="v$.mqttUser.$model"
          autocomplete="off"
          :invalid="v$.mqttUser.$error"
        ></ui-input>
      </ui-form-group>
      <ui-form-group
        :label="$t('mqttPassword')"
        :description="mqttPasswordSet ? $t('mqttPasswordKeep') : ''"
        v-if="mqttEnabled"
      >
        <ui-input
          type="password"
          v-model="v$.mqttPassword.$model"
          autocomplete="new-password"
          :placeholder="mqttPasswordSet ? '••••••••' : ''"
          :invalid="v$.mqttPassword.$error"
        ></ui-input>
      </ui-form-group>
      <ui-form-group
        :label="$t('mqttTopicPrefix')"
        :description="$t('mqttTopicPrefixHint')"
        v-if="mqttEnabled"
      >
        <ui-input
          type="text"
          v-model="v$.mqttTopicPrefix.$model"
          placeholder="hb-rf-eth/<serial>"
          :invalid="v$.mqttTopicPrefix.$error"
        ></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('mqttInterval')" v-if="mqttEnabled">
        <div class="input-group">
          <ui-input
            type="number"
            v-model="v$.mqttInterval.$model"
            min="5"
            max="3600"
            :invalid="v$.mqttInterval.$error"
          ></ui-input>
          <div class="input-group-append">
            <div class="input-group-text">s</div>
          </div>
        </div>
      </ui-form-group>
      <ui-form-group :label="$t('mqttHaDiscovery')" v-if="mqttEnabled">
        <ui-radio-group v-model="mqttHaDiscovery" :options="onOff"></ui-radio-group>
      </ui-form-group>
      <ui-form-group
        :label="$t('mqttCommands')"
        v-if="mqttEnabled"
        :description="$t('mqttCommandsHint')"
      >
        <ui-radio-group v-model="mqttCommands" :options="onOff"></ui-radio-group>
      </ui-form-group>
      <hr />
      <ui-form-group :label="$t('networkWatchdog')" :description="$t('networkWatchdogHint')">
        <ui-radio-group v-model="networkWatchdog" :options="onOff"></ui-radio-group>
      </ui-form-group>
      <ui-form-group :label="$t('networkWatchdogTimeout')" v-if="networkWatchdog">
        <div class="input-group">
          <ui-input
            type="number"
            v-model="v$.networkWatchdogTimeout.$model"
            min="2"
            max="1440"
            :invalid="v$.networkWatchdogTimeout.$error"
          ></ui-input>
          <div class="input-group-append">
            <div class="input-group-text">{{ $t('minutes') }}</div>
          </div>
        </div>
      </ui-form-group>
      <hr />
      <ui-form-group
        :label="$t('updateRepo')"
        :description="updateSource == 'original' ? $t('updateRepoOriginalHint') : $t('updateRepoHint')"
      >
        <select class="custom-select" v-model="updateSource" @change="updateSourceChanged($event.target.value)">
          <option value="original">{{ $t('updateRepoOriginal') }} ({{ originalRepo }})</option>
          <option value="custom">{{ $t('updateRepoCustom') }}</option>
        </select>
        <ui-input
          v-if="updateSource == 'custom'"
          class="mt-2"
          type="text"
          v-model="v$.updateRepo.$model"
          placeholder="KrX3D/HB-RF-ETH"
          :invalid="v$.updateRepo.$error"
          @update:model-value="rememberCustomRepo"
        ></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('updateInterval')">
        <div class="input-group">
          <ui-input
            type="number"
            v-model="v$.updateInterval.$model"
            min="1"
            max="168"
            :invalid="v$.updateInterval.$error"
          ></ui-input>
          <div class="input-group-append">
            <div class="input-group-text">{{ $t('hours') }}</div>
          </div>
        </div>
      </ui-form-group>
      <ui-form-group :label="$t('updateAuto')" :description="$t('updateAutoHint')">
        <ui-radio-group v-model="updateAuto" :options="onOff"></ui-radio-group>
      </ui-form-group>

      <ui-alert
        variant="success"
        :show="showSuccess"
        dismissible
        @dismissed="showSuccess=null"
      >{{ $t("saveSuccess") }}</ui-alert>
      <ui-alert variant="warning" :show="$store.state.settings.restartRequired">
        {{ $t("restartRequired") }}
        <button
          type="button"
          class="btn btn-warning btn-sm ml-2"
          :disabled="$store.state.system.restarting"
          @click="restartClick"
        >{{ $t("restartNow") }}</button>
      </ui-alert>
      <ui-alert
        variant="danger"
        :show="showError"
        dismissible
        @dismissed="showError=null"
      >{{ $t("saveError") }} <span v-if="invalidField">{{ $t("invalidValue", { field: invalidField }) }}</span></ui-alert>

      <ui-form-group>
        <button
          type="button"
          class="btn btn-primary btn-block"
          @click="saveSettingsClick"
          :disabled="hasErrors"
        >{{ $t('save') }}</button>
      </ui-form-group>
    </form>
  </ui-card>
</template>

<script>
import { useVuelidate } from "@vuelidate/core";
import {
  required,
  requiredIf,
  requiredUnless,
  minLength,
  maxLength,
  ipAddress,
  integer,
  between,
  helpers
} from "@vuelidate/validators";

// settings whose label has a different name than the field
const fieldLabels = { adminPassword: "changePassword", localIP: "ipAddress" }

const hostname = helpers.regex(/^[a-zA-Z0-9_-]{1,63}$/)
const githubRepo = helpers.regex(/^[A-Za-z0-9_.-]+\/[A-Za-z0-9_.-]+$/)
const mqttTopic = helpers.regex(/^[^#+\s]*$/)
const digits = helpers.regex(/^[0-9]*$/)
const domainname = helpers.regex(/^([a-zA-Z0-9_-]{1,63}\.)*[a-zA-Z0-9_-]{1,63}$/)

const ORIGINAL_REPO = "alexreinert/HB-RF-ETH";
const CUSTOM_REPO_KEY = "hb-rf-eth-custom-repo";

export default {
  name: "Settings",
  setup() {
    return { v$: useVuelidate() };
  },
  data() {
    return {
      adminPassword: "",
      adminPasswordRepeat: "",
      hostname: "",
      useDHCP: true,
      localIP: "",
      netmask: "",
      gateway: "",
      dns1: "",
      dns2: "",
      timesource: 0,
      dcfOffset: 0,
      gpsBaudrate: 9600,
      ntpServer: "",
      ledBrightness: 100,
      mqttEnabled: false,
      mqttServer: "",
      mqttPort: 1883,
      mqttUser: "",
      mqttPassword: "",
      mqttPasswordSet: false,
      mqttTopicPrefix: "",
      mqttInterval: 60,
      mqttHaDiscovery: true,
      mqttCommands: true,
      networkWatchdog: false,
      networkWatchdogTimeout: 10,
      updateRepo: "",
      updateSource: "original",
      originalRepo: ORIGINAL_REPO,
      updateInterval: 8,
      updateAuto: false,

      showSuccess: null,
      showError: null,
      invalidField: null
    };
  },
  created() {
    this.hostname = this.$store.state.settings.hostname;
    this.useDHCP = this.$store.state.settings.useDHCP;
    this.localIP = this.$store.state.settings.localIP;
    this.netmask = this.$store.state.settings.netmask;
    this.gateway = this.$store.state.settings.gateway;
    this.dns1 = this.$store.state.settings.dns1;
    this.dns2 = this.$store.state.settings.dns2;
    this.timesource = this.$store.state.settings.timesource;
    this.dcfOffset = this.$store.state.settings.dcfOffset;
    this.gpsBaudrate = this.$store.state.settings.gpsBaudrate;
    this.ntpServer = this.$store.state.settings.ntpServer;
    this.ledBrightness = this.$store.state.settings.ledBrightness;
    this.applyMqttSettings(this.$store.state.settings);

    this.unwatch = this.$store.watch(
      (state, getters) => {
        return state.settings;
      },
      (value, oldValue) => {
        this.hostname = value.hostname;
        this.useDHCP = value.useDHCP;
        this.localIP = value.localIP;
        this.netmask = value.netmask;
        this.gateway = value.gateway;
        this.dns1 = value.dns1;
        this.dns2 = value.dns2;
        this.timesource = value.timesource;
        this.dcfOffset = value.dcfOffset;
        this.gpsBaudrate = value.gpsBaudrate;
        this.ntpServer = value.ntpServer;
        this.ledBrightness = value.ledBrightness;
        this.applyMqttSettings(value);
      },
      { deep: true }
    );
  },
  beforeUnmount() {
    this.unwatch();
  },
  computed: {
    // v$.$error is only set once all fields have been touched
    hasErrors() {
      return this.v$.$errors.length > 0;
    },
    onOff() {
      return [
        { value: true, text: this.$t("enabled") },
        { value: false, text: this.$t("disabled") }
      ];
    },
    timesources() {
      return [
        { value: 0, text: this.$t("ntp") },
        { value: 1, text: this.$t("dcf") },
        { value: 2, text: this.$t("gps") }
      ];
    },
    isNtpActivated: function() {
      return this.timesource == 0;
    },
    isDcfActivated: function() {
      return this.timesource == 1;
    },
    isGpsActivated: function() {
      return this.timesource == 2;
    }
  },
  validations() {
    return {
      adminPassword: {
        minLength: minLength(5),
        maxLength: maxLength(32)
      },
      adminPasswordRepeat: {
        sameAsPassword: value => value === this.adminPassword
      },
      hostname: {
        required,
        hostname,
        maxLength: maxLength(32)
      },
      localIP: {
        required: requiredUnless(() => this.useDHCP),
        ipAddress
      },
      netmask: {
        required: requiredUnless(() => this.useDHCP),
        ipAddress
      },
      gateway: {
        required: requiredUnless(() => this.useDHCP),
        ipAddress
      },
      dns1: {
        required: requiredUnless(() => this.useDHCP),
        ipAddress
      },
      dns2: {
        ipAddress
      },
      ntpServer: {
        required: requiredIf(() => this.isNtpActivated),
        domainname,
        maxLength: maxLength(64)
      },
      dcfOffset: {
        required: requiredIf(() => this.isDcfActivated),
        digits
      },
      mqttServer: {
        required: requiredIf(() => this.mqttEnabled),
        domainname,
        maxLength: maxLength(64)
      },
      mqttPort: {
        required: requiredIf(() => this.mqttEnabled),
        integer,
        between: between(1, 65535)
      },
      mqttUser: {
        maxLength: maxLength(64)
      },
      mqttPassword: {
        maxLength: maxLength(64)
      },
      mqttTopicPrefix: {
        mqttTopic,
        maxLength: maxLength(64)
      },
      mqttInterval: {
        required: requiredIf(() => this.mqttEnabled),
        integer,
        between: between(5, 3600)
      },
      ledBrightness: {
        required,
        integer,
        between: between(0, 100)
      },
      networkWatchdogTimeout: {
        required: requiredIf(() => this.networkWatchdog),
        integer,
        between: between(2, 1440)
      },
      updateRepo: {
        required,
        githubRepo,
        maxLength: maxLength(64)
      },
      updateInterval: {
        required,
        integer,
        between: between(1, 168)
      }
    };
  },
  mounted() {
    this.$store.dispatch("settings/load");
  },
  methods: {
    // the original repository is always in the list; the last own repository
    // is kept in the browser so switching back and forth does not lose it
    updateSourceChanged(source) {
      if (source == "original") {
        this.updateRepo = ORIGINAL_REPO;
      } else {
        this.updateRepo = localStorage.getItem(CUSTOM_REPO_KEY) || "";
        this.v$.updateRepo.$touch();
      }
    },
    rememberCustomRepo(value) {
      if (value) localStorage.setItem(CUSTOM_REPO_KEY, value);
    },
    applyMqttSettings(value) {
      this.mqttEnabled = value.mqttEnabled;
      this.mqttServer = value.mqttServer;
      this.mqttPort = value.mqttPort;
      this.mqttUser = value.mqttUser;
      this.mqttPasswordSet = value.mqttPasswordSet;
      this.mqttTopicPrefix = value.mqttTopicPrefix;
      this.mqttInterval = value.mqttInterval;
      this.mqttHaDiscovery = value.mqttHaDiscovery;
      this.mqttCommands = value.mqttCommands;
      this.networkWatchdog = value.networkWatchdog;
      this.networkWatchdogTimeout = value.networkWatchdogTimeout;
      this.updateRepo = value.updateRepo;
      this.updateSource = (value.updateRepo || "").toLowerCase() == ORIGINAL_REPO.toLowerCase() ? "original" : "custom";
      this.updateInterval = value.updateInterval;
      this.updateAuto = value.updateAuto;
    },
    restartClick() {
      if (window.confirm(this.$t("restartConfirm"))) {
        this.$store.dispatch("system/restart").catch(() => {
          this.showError = true;
        });
      }
    },
    saveSettingsClick(event) {
      var self = this;

      self.v$.$touch();
      if (self.hasErrors) return;

      this.showError = false;
      this.showSuccess = false;

      this.$store
        .dispatch("settings/save", {
          adminPassword: self.adminPassword,
          hostname: self.hostname,
          useDHCP: self.useDHCP,
          localIP: self.localIP,
          netmask: self.netmask,
          gateway: self.gateway,
          dns1: self.dns1,
          dns2: self.dns2,
          timesource: self.timesource,
          dcfOffset: self.dcfOffset,
          gpsBaudrate: self.gpsBaudrate,
          ntpServer: self.ntpServer,
          ledBrightness: self.ledBrightness,
          mqttEnabled: self.mqttEnabled,
          mqttServer: self.mqttServer,
          mqttPort: self.mqttPort,
          mqttUser: self.mqttUser,
          mqttPassword: self.mqttPassword,
          mqttTopicPrefix: self.mqttTopicPrefix,
          mqttInterval: self.mqttInterval,
          mqttHaDiscovery: self.mqttHaDiscovery,
          mqttCommands: self.mqttCommands,
          networkWatchdog: self.networkWatchdog,
          networkWatchdogTimeout: self.networkWatchdogTimeout,
          updateRepo: self.updateRepo,
          updateInterval: self.updateInterval,
          updateAuto: self.updateAuto
        })
        .then(
          () => {
            self.showSuccess = true;
            // saving again must not count as another password change
            self.adminPassword = "";
            self.adminPasswordRepeat = "";
            self.v$.adminPassword.$reset();
            self.v$.adminPasswordRepeat.$reset();
            // stored now; the field shows the mask instead of the plain text
            self.mqttPassword = "";
            self.v$.mqttPassword.$reset();
          },
          error => {
            // the firmware names the first field it rejected
            const field = error && error.response && error.response.data && error.response.data.field;
            self.invalidField = field ? self.$t(fieldLabels[field] || field) : null;
            self.showError = true;
          }
        );
    }
  },
  i18n: {
    messages: {
      de: {
        title: "Einstellungen",
        changePassword: "Passwort ändern",
        repeatPassword: "Passwort wiederholen",
        hostname: "Hostname",
        dhcp: "DHCP",
        enabled: "Aktiv",
        disabled: "Deaktiviert",
        ipAddress: "IP Adresse",
        netmask: "Netzmaske",
        gateway: "Gateway",
        dns1: "Primärer DNS Server",
        dns2: "Sekundärer DNS Server",
        timesource: "Zeitquelle",
        ntp: "NTP",
        dcf: "DCF",
        gps: "GPS",
        ntpServer: "NTP Server",
        dcfOffset: "DCF Versatz",
        gpsBaudrate: "GPS Baudrate",
        ledBrightness: "LED Helligkeit",
        mqtt: "MQTT",
        mqttServer: "MQTT Broker",
        mqttPort: "MQTT Port",
        mqttUser: "MQTT Benutzer",
        mqttPassword: "MQTT Passwort",
        mqttPasswordKeep: "Leer lassen, um das gespeicherte Passwort beizubehalten.",
        mqttTopicPrefix: "MQTT Topic Präfix",
        mqttTopicPrefixHint: "Leer lassen für hb-rf-eth/<Seriennummer>.",
        mqttInterval: "Sendeintervall",
        mqttHaDiscovery: "Home Assistant Discovery",
        mqttCommands: "MQTT Befehle",
        mqttCommandsHint: "Neustart, LED Helligkeit, Netzwerk-Watchdog und Firmware Update über MQTT / Home Assistant steuern.",
        ledBrightnessHint: "Wird sofort übernommen.",
        networkWatchdog: "Netzwerk-Watchdog",
        networkWatchdogHint:
          "Startet die Platine neu, wenn Netzwerkverbindung, IP Adresse oder Gateway (Ping) für die eingestellte Zeit fehlen. Wiederholte Neustarts warten jeweils doppelt so lange (max. 24 Stunden).",
        networkWatchdogTimeout: "Neustart nach",
        minutes: "Minuten",
        hours: "Stunden",
        updateRepo: "Update Quelle (GitHub)",
        updateRepoOriginal: "Original",
        updateRepoCustom: "Eigenes Repository...",
        updateRepoHint: "GitHub Repository im Format Besitzer/Name, z.B. ein Fork.",
        updateRepoOriginalHint: "Wie bisher werden Board, Seriennummer und Version an debmatic.de gemeldet.",
        updateInterval: "Prüfintervall",
        updateAuto: "Automatisch installieren",
        updateAutoHint: "Installiert neuere Versionen ohne Rückfrage. Die Platine startet dabei neu.",
        save: "Speichern",
        saveSuccess: "Einstellungen wurden erfolgreich gespeichert.",
        restartRequired: "Einige Änderungen werden erst nach einem Neustart aktiv.",
        restartNow: "Jetzt neu starten",
        restartConfirm:
          "HB-RF-ETH jetzt neu starten? Die Verbindung zur CCU wird dabei getrennt, die CCU Software muss danach neu gestartet werden.",
        invalidValue: "Ungültiger Wert: {field}",
        saveError:
          "Beim Speichern der Einstellungen ist ein Fehler aufgetreten."
      },
      en: {
        title: "Settings",
        changePassword: "Change Password",
        repeatPassword: "Repeat Password",
        hostname: "Hostname",
        dhcp: "DHCP",
        enabled: "Enabled",
        disabled: "Disabled",
        ipAddress: "IP address",
        netmask: "Netmask",
        gateway: "Gateway",
        dns1: "Primary DNS",
        dns2: "Secondary DNS",
        timesource: "Timesource",
        ntp: "NTP",
        dcf: "DCF",
        gps: "GPS",
        ntpServer: "NTP Server",
        dcfOffset: "DCF Offset",
        gpsBaudrate: "GPS Baudrate",
        ledBrightness: "LED brightness",
        mqtt: "MQTT",
        mqttServer: "MQTT broker",
        mqttPort: "MQTT port",
        mqttUser: "MQTT user",
        mqttPassword: "MQTT password",
        mqttPasswordKeep: "Leave empty to keep the stored password.",
        mqttTopicPrefix: "MQTT topic prefix",
        mqttTopicPrefixHint: "Leave empty for hb-rf-eth/<serial>.",
        mqttInterval: "Publish interval",
        mqttHaDiscovery: "Home Assistant discovery",
        mqttCommands: "MQTT commands",
        mqttCommandsHint: "Control restart, LED brightness, network watchdog and firmware update via MQTT / Home Assistant.",
        ledBrightnessHint: "Applied immediately.",
        networkWatchdog: "Network watchdog",
        networkWatchdogHint:
          "Restarts the board when the network link, IP address or gateway (ping) is missing for the configured time. Each repeated restart waits twice as long (max. 24 hours).",
        networkWatchdogTimeout: "Restart after",
        minutes: "minutes",
        hours: "hours",
        updateRepo: "Update source (GitHub)",
        updateRepoOriginal: "Original",
        updateRepoCustom: "Own repository...",
        updateRepoHint: "GitHub repository as owner/name, e.g. a fork.",
        updateRepoOriginalHint: "As before, board, serial number and version are reported to debmatic.de.",
        updateInterval: "Check interval",
        updateAuto: "Install automatically",
        updateAutoHint: "Installs newer versions without asking. The board restarts.",
        save: "Save",
        saveSuccess: "Settings were successfully saved.",
        restartRequired: "Some changes only take effect after a restart.",
        restartNow: "Restart now",
        restartConfirm:
          "Restart the HB-RF-ETH now? This drops the connection to the CCU, the CCU software has to be restarted afterwards.",
        invalidValue: "Invalid value: {field}",
        saveError: "An error occured while saving the settings."
      }
    }
  }
};
</script>
