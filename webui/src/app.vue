<template>
  <div id="app" class="container" style="max-width: 760px">
    <Header></Header>
    <b-alert variant="warning" :show="$store.state.login.isLoggedIn && $store.state.login.defaultPassword">
      {{ $t('defaultPassword') }}
      <router-link v-if="$route.path != '/settings'" to="/settings" class="alert-link">{{ $t('changePassword') }}</router-link>
    </b-alert>
    <router-view></router-view>
  </div>
</template>

<script>
import Vue from "vue";

import { AlertPlugin } from "bootstrap-vue/esm/components/alert";
Vue.use(AlertPlugin);

import Header from "./header.vue";

export default {
  name: "App",
  components: {
    Header
  },
  i18n: {
    locale: navigator.language,
    fallbackLocale: "en",
    messages: {
      de: {
        defaultPassword:
          "Es ist noch das Standardpasswort aktiv. Jeder im Netzwerk kann sich damit anmelden und Firmware installieren. Bitte in den Einstellungen ein eigenes Passwort setzen.",
        changePassword: "Passwort ändern",
      },
      en: {
        defaultPassword:
          "The default password is still active. Anyone on the network can log in with it and install firmware. Please set your own password in the settings.",
        changePassword: "Change password",
      }
    }
  }
};
</script>