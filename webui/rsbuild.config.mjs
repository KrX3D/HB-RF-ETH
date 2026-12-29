import { defineConfig } from "@rsbuild/core";
import { pluginVue2 } from "@rsbuild/plugin-vue2";

// The firmware embeds the output under fixed names, see ../build_webui.py
export default defineConfig({
  plugins: [pluginVue2()],
  source: {
    entry: { main: "./src/main.js" },
    // vuelidate reads this without checking that `process` exists; without it
    // the build succeeds but the page stays blank
    define: { "process.env.BUILD": JSON.stringify("npm") }
  },
  html: { template: "./index.htm", favicon: "./favicon.ico" },
  splitChunks: false,
  output: {
    filenameHash: false,
    filename: { html: "index.html" },
    distPath: { js: "", css: "" },
    legalComments: "none",
    overrideBrowserslist: [
      "chrome >= 107",
      "edge >= 107",
      "firefox >= 104",
      "safari >= 16"
    ]
  }
});
