import { defineConfig } from "@rsbuild/core";
import { pluginVue } from "@rsbuild/plugin-vue";

// The firmware embeds the output under fixed names, see ../build_webui.py
export default defineConfig({
  plugins: [pluginVue()],
  source: {
    entry: { main: "./src/main.js" }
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
