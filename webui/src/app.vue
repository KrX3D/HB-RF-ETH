<template>
  <div class="container" style="max-width: 760px">
    <Header></Header>
    <ui-alert variant="warning" :show="$store.state.login.isLoggedIn && $store.state.login.defaultPassword">
      {{ $t('defaultPassword') }}
      <router-link v-if="$route.path != '/settings'" to="/settings" class="alert-link">{{ $t('changePassword') }}</router-link>
    </ui-alert>
    <router-view></router-view>
  </div>
</template>

<script>
import Header from "./header.vue";

export default {
  name: "App",
  components: {
    Header
  },
  i18n: {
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