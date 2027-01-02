<template>
  <nav class="navbar navbar-dark bg-primary navbar-expand-sm mb-3 mt-3 rounded">
    <h1 class="navbar-brand font-weight-bold">HB-RF-ETH</h1>
    <button
      type="button"
      class="navbar-toggler"
      aria-label="Toggle navigation"
      aria-controls="nav-collapse"
      :aria-expanded="menuOpen"
      @click="menuOpen = !menuOpen"
    ><span class="navbar-toggler-icon"></span></button>
    <ui-collapse id="nav-collapse" class="navbar-collapse" :open="menuOpen">
      <ul class="navbar-nav">
        <li class="nav-item"><a href="/" class="nav-link">{{ $t('home') }}</a></li>
        <li class="nav-item"><a href="/settings" class="nav-link">{{ $t('settings') }}</a></li>
        <li class="nav-item"><a href="/firmware" class="nav-link">{{ $t('firmware') }}</a></li>
        <li class="nav-item"><a href="/about" class="nav-link">{{ $t('about') }}</a></li>
      </ul>
      <ul class="navbar-nav ml-auto">
        <li class="form-inline flex-nowrap">
          <button
            type="button"
            class="btn btn-outline-light btn-sm theme-toggle"
            :title="themeTitle"
            :aria-label="themeTitle"
            @click.prevent="$store.dispatch('theme/cycle')"
          >{{ themeIcon }}</button>
          <template v-if="$store.state.login.isLoggedIn">
            <button
              type="button"
              class="btn btn-outline-light btn-sm ml-2"
              :disabled="$store.state.system.restarting"
              @click.prevent="restart"
            >{{ $store.state.system.restarting ? $t('restarting') : $t('restart') }}</button>
            <button type="button" class="btn btn-outline-light btn-sm ml-2" @click.prevent="logout">{{ $t('logout') }}</button>
          </template>
        </li>
      </ul>
    </ui-collapse>
  </nav>
</template>

<script>
export default {
  name: "Header",
  data() {
    return {
      menuOpen: false
    };
  },
  computed: {
    themeIcon() {
      // U+FE0E forces text instead of emoji glyphs
      return { light: "\u2600\uFE0E", dark: "\u263E\uFE0E", system: "\u25D0\uFE0E" }[this.$store.state.theme.mode];
    },
    themeTitle() {
      return this.$t("theme") + ": " + this.$t("theme_" + this.$store.state.theme.mode);
    }
  },
  methods: {
    restart() {
      if (window.confirm(this.$t("restartConfirm"))) {
        this.$store.dispatch("system/restart").catch(() => window.alert(this.$t("restartError")));
      }
    },
    logout() {
      this.$store.dispatch("login/logout");
      this.$router.go();
    }
  },
  i18n: {
    messages: {
      de: {
        home: "Status",
        settings: "Einstellungen",
        firmware: "Firmware",
        about: "Über",
        logout: "Abmelden",
        restart: "Neustart",
        restarting: "Startet neu...",
        restartConfirm:
          "HB-RF-ETH jetzt neu starten? Die Verbindung zur CCU wird dabei getrennt, die CCU Software muss danach neu gestartet werden.",
        restartError: "Der Neustart konnte nicht ausgelöst werden.",
        theme: "Darstellung",
        theme_light: "Hell",
        theme_dark: "Dunkel",
        theme_system: "Wie System",
      },
      en: {
        home: "Home",
        settings: "Settings",
        firmware: "Firmware",
        about: "About",
        logout: "Logout",
        restart: "Restart",
        restarting: "Restarting...",
        restartConfirm:
          "Restart the HB-RF-ETH now? This drops the connection to the CCU, the CCU software has to be restarted afterwards.",
        restartError: "The restart could not be triggered.",
        theme: "Theme",
        theme_light: "Light",
        theme_dark: "Dark",
        theme_system: "Same as system",
      }
    }
  }
};
</script>