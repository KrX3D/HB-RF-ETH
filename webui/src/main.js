import { createApp } from 'vue'
import { createStore } from 'vuex'
import { createRouter, createWebHistory } from 'vue-router'

import Axios from 'axios'

import 'bootstrap/dist/css/bootstrap.css'
import './theme.css'

import { moduleTheme, initTheme } from './theme.js'

import components from './components/index.js'
import i18n from './i18n.js'

import App from './app.vue'
import Home from './home.vue'
import Settings from "./settings.vue";
import FirmwareUpdate from "./firmwareupdate.vue";
import Login from './login.vue'
import About from './about.vue'

const moduleLogin = {
  namespaced: true,
  state: () => ({
    isLoggedIn: localStorage.getItem("hb-rf-eth-pw") != null,
    token: localStorage.getItem("hb-rf-eth-pw"),
    defaultPassword: localStorage.getItem("hb-rf-eth-default-pw") != null
  }),
  mutations: {
    // session: { token, defaultPassword } from /login.json or, after a password change, /settings.json
    login(state, session) {
      localStorage.setItem("hb-rf-eth-pw", session.token);
      if (session.defaultPassword) {
        localStorage.setItem("hb-rf-eth-default-pw", "1");
      } else {
        localStorage.removeItem("hb-rf-eth-default-pw");
      }
      state.token = session.token;
      state.defaultPassword = !!session.defaultPassword;
      state.isLoggedIn = true;
    },
    logout(state) {
      state.isLoggedIn = false;
      localStorage.removeItem("hb-rf-eth-pw");
      localStorage.removeItem("hb-rf-eth-default-pw");
      state.token = "";
      state.defaultPassword = false;
    },
  },
  actions: {
    // rejects with the number of seconds to wait before the next attempt
    tryLogin(context, password) {
      return new Promise((resolve, reject) => {
        Axios
          .post("/login.json", { password: password })
          .then(
            response => {
              if (response.data.isAuthenticated) {
                context.commit("login", response.data);

                resolve();
              } else {
                reject(response.data.retryAfter || 0);
              }
            },
            error => {
              reject((error.response && error.response.data && error.response.data.retryAfter) || 0);
            })
      });
    },
    logout(context) {
      context.commit("logout");
    }
  }
};

const moduleSysInfo = {
  namespaced: true,
  state: () => ({
    serial: "",
    currentVersion: "",
    latestVersion: "",
    rawUartRemoteAddress: "",
    memoryUsage: 0.0,
    cpuUsage: 0.0,
    radioModuleType: "",
    radioModuleSerial: "",
    radioModuleBidCosRadioMAC: "",
    radioModuleHmIPRadioMAC: "",
    radioModuleSGTIN: "",
    ccuRestartRequired: false,
    resetReason: ""
  }),
  mutations: {
    sysInfo(state, newState) {
      state.serial = newState.serial;
      state.currentVersion = newState.currentVersion;
      state.latestVersion = newState.latestVersion;
      state.rawUartRemoteAddress = newState.rawUartRemoteAddress;
      state.memoryUsage = newState.memoryUsage;
      state.cpuUsage = newState.cpuUsage;
      state.radioModuleType = newState.radioModuleType;
      state.radioModuleSerial = newState.radioModuleSerial;
      state.radioModuleBidCosRadioMAC = newState.radioModuleBidCosRadioMAC;
      state.radioModuleHmIPRadioMAC = newState.radioModuleHmIPRadioMAC;
      state.radioModuleSGTIN = newState.radioModuleSGTIN;
      state.ccuRestartRequired = newState.ccuRestartRequired;
      state.resetReason = newState.resetReason;
    },
  },
  actions: {
    update(context) {
      return new Promise((resolve, reject) => {
        Axios
          .get("/sysinfo.json")
          .then(
            response => {
              context.commit("sysInfo", response.data.sysInfo);
              resolve();
            }
            ,
            () => {
              reject();
            });
      });
    }
  }
};

const moduleSettings = {
  namespaced: true,
  state: () => ({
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
    mqttPasswordSet: false,
    mqttTopicPrefix: "",
    mqttInterval: 60,
    mqttHaDiscovery: true,
    mqttCommands: true,
    networkWatchdog: false,
    networkWatchdogTimeout: 10,
    updateRepo: "alexreinert/HB-RF-ETH",
    updateInterval: 8,
    updateAuto: false,
    restartRequired: false,
  }),
  mutations: {
    settings(state, value) {
      state.hostname = value.hostname;
      state.useDHCP = value.useDHCP;
      state.localIP = value.localIP;
      state.netmask = value.netmask;
      state.gateway = value.gateway;
      state.dns1 = value.dns1;
      state.dns2 = value.dns2;
      state.timesource = value.timesource;
      state.dcfOffset = value.dcfOffset;
      state.gpsBaudrate = value.gpsBaudrate;
      state.ntpServer = value.ntpServer;
      state.ledBrightness = value.ledBrightness;
      state.mqttEnabled = value.mqttEnabled;
      state.mqttServer = value.mqttServer;
      state.mqttPort = value.mqttPort;
      state.mqttUser = value.mqttUser;
      state.mqttPasswordSet = value.mqttPasswordSet;
      state.mqttTopicPrefix = value.mqttTopicPrefix;
      state.mqttInterval = value.mqttInterval;
      state.mqttHaDiscovery = value.mqttHaDiscovery;
      state.mqttCommands = value.mqttCommands;
      state.networkWatchdog = value.networkWatchdog;
      state.networkWatchdogTimeout = value.networkWatchdogTimeout;
      state.updateRepo = value.updateRepo;
      state.updateInterval = value.updateInterval;
      state.updateAuto = value.updateAuto;
    },
    restartRequired(state, value) {
      state.restartRequired = value;
    },
  },
  actions: {
    load(context) {
      return new Promise((resolve, reject) => {
        Axios
          .get("/settings.json")
          .then(
            response => {
              context.commit("settings", response.data.settings);
              resolve();
            },
            () => { reject(); });
      });
    },
    save(context, settings) {
      return new Promise((resolve, reject) => {
        Axios
          .post("/settings.json", settings)
          .then(
            response => {
              context.commit("settings", response.data.settings);
              // changing the password ends all sessions, this one gets a new token
              if (response.data.token) {
                context.commit("login/login", response.data, { root: true });
              }
              if (response.data.restartRequired) {
                context.commit("restartRequired", true);
              }
              resolve();
            },
            error => { reject(error); });
      });
    }
  }
};

const moduleSystem = {
  namespaced: true,
  state: () => ({
    restarting: false,
  }),
  mutations: {
    restarting(state, value) {
      state.restarting = value;
    },
  },
  actions: {
    // restarts the board and reloads the page once it answers again
    restart(context) {
      context.commit("restarting", true);
      return Axios.post("/api/restart").then(() => {
        var waitUntilBack = () => {
          setTimeout(() => {
            Axios.get("/sysinfo.json", { timeout: 2000 }).then(
              () => { window.location.reload(); },
              () => { waitUntilBack(); });
          }, 3000);
        };
        waitUntilBack();
      }, (err) => {
        context.commit("restarting", false);
        return Promise.reject(err);
      });
    }
  }
};

const moduleOnlineUpdate = {
  namespaced: true,
  state: () => ({
    state: "idle",
    repo: "",
    installedVersion: "",
    latestVersion: "",
    available: false,
    installable: false,
    releaseUrl: "",
    progress: 0,
    error: "",
  }),
  mutations: {
    update(state, value) {
      Object.assign(state, value);
    },
  },
  actions: {
    load(context) {
      return Axios.get("/api/update").then(response => context.commit("update", response.data.update));
    },
    check(context) {
      return Axios.post("/api/update/check").then(response => context.commit("update", response.data.update));
    },
    install(context, force) {
      return Axios.post("/api/update/install", { force: !!force }).then(response => {
        context.commit("update", response.data.update);
        return response.data.accepted;
      });
    }
  }
};

const moduleFirmwareUpdate = {
  namespaced: true,
  state: () => ({
    progress: 0,
  }),
  mutations: {
    progress(state, value) {
      state.progress = value;
    },
  },
  actions: {
    update(context, file) {
      return new Promise((resolve, reject) => {
        context.commit("progress", 0);

        var form = new FormData();
        form.append("file", file, file.name);
        form.append("upload_file", true);

        Axios
          .post("/ota_update", form, {
            headers: {
              'Content-Type': 'multipart/form-data'
            },
            onUploadProgress: event => {
              if (event.lengthComputable) {
                context.commit("progress", Math.ceil((event.loaded || event.position) / event.total * 100));
              }
            }
          })
          .then(
            response => {
              context.commit("progress", 0);
              resolve();
            },
            (err) => {
              // the upload button stays disabled while this is not 0
              context.commit("progress", 0);
              reject();
            });
      });
    }
  }
};

const store = createStore({
  modules: {
    login: moduleLogin,
    theme: moduleTheme,
    sysInfo: moduleSysInfo,
    settings: moduleSettings,
    firmwareUpdate: moduleFirmwareUpdate,
    system: moduleSystem,
    onlineUpdate: moduleOnlineUpdate,
  }
});

const router = createRouter({
  history: createWebHistory(),
  routes: [
    { path: '/', component: Home },
    { path: '/settings', component: Settings, meta: { requiresAuth: true } },
    { path: '/firmware', component: FirmwareUpdate, meta: { requiresAuth: true } },
    { path: '/about', component: About },
    { path: '/login', component: Login },
  ]
});

router.beforeEach(to => {
  if (to.meta.requiresAuth && !store.state.login.isLoggedIn) {
    return {
      path: '/login',
      query: { redirect: to.fullPath }
    };
  }
});

Axios.interceptors.request.use(
  request => {
    if (store.state.login.isLoggedIn) {
      request.headers['Authorization'] = 'Token ' + store.state.login.token;
    }
    return request;
  },
  error => { Promise.reject(error) }
);

Axios.interceptors.response.use(
  response => { return response; },
  error => {
    if (error.response && error.response.status == 401) {
      store.dispatch("login/logout");
      router.go();
    }

    return Promise.reject(error);
  }
);

initTheme(store);

const app = createApp(App).use(store).use(router).use(i18n).use(components);
router.isReady().then(() => app.mount('#app'));
