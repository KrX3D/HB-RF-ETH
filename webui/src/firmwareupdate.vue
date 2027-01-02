<template>
  <ui-card :title="$t('title')">
    <form @submit.prevent>
      <ui-form-group :label="$t('installedVersion')">
        <ui-input type="text" :model-value="$store.state.sysInfo.currentVersion" disabled></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('updateSource')">
        <ui-input type="text" :model-value="online.repo" disabled></ui-input>
      </ui-form-group>
      <ui-form-group :label="$t('latestVersion')">
        <div class="input-group">
          <ui-input type="text" :model-value="latestVersionText" disabled></ui-input>
          <div class="input-group-append">
            <button
              type="button"
              class="btn btn-outline-secondary"
              :disabled="busy"
              @click="checkClick"
            >{{ $t('checkNow') }}</button>
          </div>
        </div>
      </ui-form-group>
      <ui-alert variant="danger" :show="online.state == 'error' && !!online.error">{{ online.error }}</ui-alert>
      <ui-alert variant="warning" :show="online.available && online.state != 'installing' && online.state != 'installed'">
        <text-with-slots :text="$t('updateAvailable')">
          <template #latestVersion>
            <span>{{ online.latestVersion }}</span>
          </template>
          <template #release>
            <a :href="online.releaseUrl" class="alert-link" target="_blank" rel="noopener">{{ $t('releaseNotes') }}</a>
          </template>
        </text-with-slots>
      </ui-alert>
      <div class="progress mb-3" style="height: 1.5rem" v-if="online.state == 'installing'">
        <div
          class="progress-bar progress-bar-striped progress-bar-animated"
          role="progressbar"
          aria-valuemin="0"
          aria-valuemax="100"
          :aria-valuenow="online.progress"
          :style="{ width: online.progress + '%' }"
        >{{ online.progress }} %</div>
      </div>
      <ui-alert variant="success" :show="online.state == 'installed'">{{ $t('installDone') }}</ui-alert>
      <ui-form-group v-if="online.installable">
        <button
          type="button"
          class="btn btn-primary btn-block"
          :disabled="busy || !online.available"
          @click="installClick"
        >{{ $t('install') }}</button>
      </ui-form-group>
      <hr />
      <ui-form-group :label="$t('updateFile')">
        <div class="custom-file">
          <input
            ref="file"
            id="firmware-file"
            type="file"
            accept=".bin"
            class="custom-file-input"
            @change="file = $event.target.files[0] || null"
          />
          <label class="custom-file-label" for="firmware-file" :data-browse="$t('browse')">{{ file ? file.name : $t('noFileChosen') }}</label>
        </div>
      </ui-form-group>
      <div class="progress mb-3" v-if="$store.state.firmwareUpdate.progress > 0">
        <div
          class="progress-bar progress-bar-striped progress-bar-animated"
          role="progressbar"
          aria-valuemin="0"
          aria-valuemax="100"
          :aria-valuenow="$store.state.firmwareUpdate.progress"
          :style="{ width: $store.state.firmwareUpdate.progress + '%' }"
        ></div>
      </div>
      <ui-alert
        variant="success"
        :show="showSuccess"
        dismissible
        @dismissed="showSuccess=null"
      >
        {{ $t("uploadSuccess") }}
        <button
          type="button"
          class="btn btn-success btn-sm ml-2"
          :disabled="$store.state.system.restarting"
          @click="restartClick"
        >{{ $t("restartNow") }}</button>
      </ui-alert>
      <ui-alert
        variant="danger"
        :show="showError"
        dismissible
        @dismissed="showError=null"
      >{{ $t("uploadError") }}</ui-alert>
      <ui-form-group>
        <button
          type="button"
          class="btn btn-primary btn-block"
          :disabled="file==null || $store.state.firmwareUpdate.progress>0"
          @click="firmwareUpdateClick"
        >{{ $t('upload') }}</button>
      </ui-form-group>
    </form>
  </ui-card>
</template>

<script>
export default {
  name: "FirmwareUpdate",
  data() {
    return {
      file: null,
      showError: false,
      showSuccess: false,
      waitForRestart: false
    };
  },
  computed: {
    online() {
      return this.$store.state.onlineUpdate;
    },
    busy() {
      return ["checking", "installing", "installed"].indexOf(this.online.state) >= 0;
    },
    latestVersionText() {
      if (this.online.state == "checking") return this.$t("checking");
      if (!this.online.latestVersion || this.online.latestVersion == "n/a") return this.$t("unknown");
      return this.online.latestVersion;
    }
  },
  methods: {
    checkClick() {
      this.$store.dispatch("onlineUpdate/check");
    },
    installClick() {
      if (window.confirm(this.$t("installConfirm", { version: this.online.latestVersion }))) {
        this.$store.dispatch("onlineUpdate/install", false);
      }
    },
    restartClick() {
      if (window.confirm(this.$t("restartConfirm"))) {
        this.$store.dispatch("system/restart").catch(() => {
          this.showError = true;
        });
      }
    },
    firmwareUpdateClick(event) {
      var self = this;
      this.showError = null;
      this.showSuccess = null;
      this.$store.dispatch("firmwareUpdate/update", this.file).then(
        () => {
          self.showSuccess = true;
          self.file = null;
          // gone if the user left the page during the upload
          if (self.$refs.file) self.$refs.file.value = "";
        },
        () => {
          self.showError = true;
        }
      );
    }
  },
  mounted() {
    this.$store.dispatch("sysInfo/update");
    this.$store.dispatch("onlineUpdate/load");
    this.pollTimer = setInterval(() => {
      // the board restarts by itself after an online update, reload once it is back
      if (this.online.state == "installed") {
        this.$store.dispatch("onlineUpdate/load").catch(() => {
          this.waitForRestart = true;
        });
        if (this.waitForRestart) {
          this.$store.dispatch("sysInfo/update").then(() => window.location.reload(), () => {});
        }
      } else {
        this.$store.dispatch("onlineUpdate/load").catch(() => {});
      }
    }, 2000);
  },
  beforeUnmount() {
    clearInterval(this.pollTimer);
  },
  i18n: {
    messages: {
      de: {
        title: "Firmware",
        installedVersion: "Installierte Version",
        updateAvailable: "Version {latestVersion} ist verfügbar ({release}).",
        updateSource: "Update Quelle",
        latestVersion: "Neueste Version",
        checkNow: "Jetzt prüfen",
        checking: "Wird geprüft...",
        unknown: "Unbekannt",
        releaseNotes: "Änderungen",
        install: "Update installieren",
        installConfirm:
          "Version {version} jetzt installieren? Die Platine startet danach neu, die CCU Software muss danach neu gestartet werden.",
        installDone: "Update installiert, die Platine startet neu...",
        restartNow: "Jetzt neu starten",
        restartConfirm:
          "HB-RF-ETH jetzt neu starten? Die Verbindung zur CCU wird dabei getrennt, die CCU Software muss danach neu gestartet werden.",
        updateFile: "Firmware Datei",
        noFileChosen: "Keine Datei ausgewählt",
        browse: "Datei auswählen",
        upload: "Hochladen",
        uploadSuccess:
          "Die Firmware wurde erfolgreich hochgeladen. Sie wird nach einem Neustart aktiv.",
        uploadError: "Es ist ein Fehler aufgetreten."
      },
      en: {
        title: "Firmware",
        installedVersion: "Installed version",
        updateAvailable: "Version {latestVersion} is available ({release}).",
        updateSource: "Update source",
        latestVersion: "Latest version",
        checkNow: "Check now",
        checking: "Checking...",
        unknown: "Unknown",
        releaseNotes: "release notes",
        install: "Install update",
        installConfirm:
          "Install version {version} now? The board restarts afterwards, the CCU software has to be restarted then.",
        installDone: "Update installed, the board is restarting...",
        restartNow: "Restart now",
        restartConfirm:
          "Restart the HB-RF-ETH now? This drops the connection to the CCU, the CCU software has to be restarted afterwards.",
        updateFile: "Firmware file",
        noFileChosen: "No file chosen",
        browse: "Browse",
        upload: "Upload",
        uploadSuccess:
          "Firmware successfully uploaded. It becomes active after a restart.",
        uploadError: "An error occured."
      }
    }
  }
};
</script>
