<template>
  <ui-card :title="$t('title')">
    <form @submit.prevent="loginClick">
      <ui-form-group :label="$t('password')">
        <ui-input
          type="password"
          v-model="v$.password.$model"
          :invalid="v$.password.$error"
        ></ui-input>
      </ui-form-group>
      <ui-alert
        variant="danger"
        :show="showError"
        dismissible
        @dismissed="showError=null"
      >{{ $t('loginError') }}</ui-alert>
      <ui-alert
        variant="warning"
        :show="waitSeconds"
        @count-down="waitSeconds=$event"
      >{{ $t('loginWait', { seconds: waitSeconds }) }}</ui-alert>
      <ui-form-group>
        <button
          type="submit"
          class="btn btn-primary btn-block"
          :disabled="password==null||password==''||waitSeconds>0"
        >{{ $t('login') }}</button>
      </ui-form-group>
    </form>
  </ui-card>
</template>

<script>
import { useVuelidate } from "@vuelidate/core";
import { required } from "@vuelidate/validators";

export default {
  name: "Login",
  setup() {
    return { v$: useVuelidate() };
  },
  data() {
    return {
      password: "",
      showError: null,
      waitSeconds: 0
    };
  },
  validations() {
    return {
      password: { required }
    };
  },
  methods: {
    loginClick() {
      if (this.password == null || this.password == "" || this.waitSeconds > 0) return;
      var self = this;
      this.showError = null;
      this.$store.dispatch("login/tryLogin", this.password).then(
        () => {
          self.$router.push(self.$route.query.redirect || "/");
        },
        waitSeconds => {
          self.showError = 10;
          self.waitSeconds = waitSeconds;
        }
      );
    }
  },
  i18n: {
    messages: {
      de: {
        title: "Bitte anmelden",
        password: "Passwort",
        login: "Anmelden",
        loginError: "Anmelden war nicht erfolgreich.",
        loginWait: "Zu viele Fehlversuche. Nächster Versuch in {seconds} Sekunden möglich."
      },
      en: {
        title: "Please log in",
        password: "Password",
        login: "Login",
        loginError: "Login was not successful.",
        loginWait: "Too many failed attempts. You can try again in {seconds} seconds."
      }
    }
  }
};
</script>
