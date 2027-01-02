// Serves dist/*.gz like the firmware does, with sample data for the API, and
// opens the pages in headless Chrome. Fails if a page stays blank or throws an
// error. Run after the firmware build.
import { execFile } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { createServer } from "node:http";
import { promisify } from "node:util";
import { gunzipSync } from "node:zlib";

const run = promisify(execFile);
const dist = new URL("./dist/", import.meta.url);
const types = {
  "/main.js": "application/javascript",
  "/main.css": "text/css",
  "/favicon.ico": "image/x-icon"
};

const api = {
  "/sysinfo.json": { sysInfo: { currentVersion: "1.0.0", cpuUsage: 12.34, memoryUsage: 56.78, resetReason: "webui" } },
  "/settings.json": {
    settings: {
      hostname: "hb-rf-eth",
      useDHCP: true,
      timesource: 0,
      dcfOffset: 40000,
      gpsBaudrate: 9600,
      ntpServer: "pool.ntp.org",
      ledBrightness: 100,
      mqttEnabled: true,
      mqttServer: "broker",
      mqttPort: 1883,
      mqttUser: "",
      mqttTopicPrefix: "",
      mqttInterval: 60,
      mqttHaDiscovery: true,
      mqttCommands: true,
      networkWatchdog: false,
      networkWatchdogTimeout: 10,
      updateRepo: "owner/name",
      updateInterval: 8,
      updateAuto: false
    }
  },
  "/api/update": {
    update: { state: "idle", latestVersion: "1.0.1", available: true, installable: true, releaseUrl: "https://example.org/release" }
  }
};

// These run in the page
function startUpload() {
  const input = document.querySelector("input[type=file]");
  const files = new DataTransfer();
  files.items.add(new File(["firmware"], "firmware.bin"));
  input.files = files.files;
  input.dispatchEvent(new Event("change"));
  setTimeout(() => [...document.querySelectorAll("button.btn-block")].pop().click(), 100);
}
function failedUpload() {
  startUpload();
  setTimeout(() => {
    const button = [...document.querySelectorAll("button.btn-block")].pop();
    const error = document.querySelector(".alert-danger");
    document.body.dataset.result = error && !button.disabled ? "can-retry" : "blocked";
  }, 1500);
}
function leaveDuringUpload() {
  startUpload();
  // at the same moment as the upload: virtual time stands still while a request is running
  setTimeout(() => document.querySelector(".alert a[href='/settings']").click(), 100);
}

// expected: text in the rendered page that only shows up with its data loaded
const checks = [
  { page: "/", expected: "12.34%" },
  { page: "/about", expected: "list-group-item" },
  { page: "/login", expected: 'type="password"' },
  { page: "/settings", name: "/settings without login", expected: 'type="password"' },
  { page: "/settings", login: true, expected: 'placeholder="hb-rf-eth/' },
  { page: "/firmware", login: true, expected: "https://example.org/release" },
  {
    page: "/firmware",
    name: "/firmware, retry after a failed upload",
    login: true,
    action: failedUpload,
    upload: { status: 500, delay: 0 },
    expected: 'data-result="can-retry"'
  },
  {
    page: "/firmware",
    name: "/firmware, leave during an upload",
    login: true,
    action: leaveDuringUpload,
    upload: { status: 200, delay: 1000 },
    expected: 'placeholder="hb-rf-eth/'
  }
];

const browsers = [
  process.env.CHROME,
  "/usr/bin/google-chrome",
  "/usr/bin/chromium",
  "/usr/bin/chromium-browser",
  "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
];
const chrome = browsers.find(path => path && existsSync(path));
if (!chrome) {
  console.error("Chrome not found, set CHROME to its path");
  process.exit(1);
}

// Runs before main.js: sets the login, reports errors in the DOM, starts the action
function pageSetup({ login, action }) {
  return `<script>
    localStorage.clear();
    ${login ? 'localStorage.setItem("hb-rf-eth-pw", "token"); localStorage.setItem("hb-rf-eth-default-pw", "1");' : ""}
    const report = error => { if (error instanceof Error) document.documentElement.dataset.error = error.message; };
    addEventListener("error", event => report(event.error));
    addEventListener("unhandledrejection", event => report(event.reason));
    ${action ? `${startUpload}\n${action}\naddEventListener("load", () => setTimeout(${action.name}, 500));` : ""}
  </script>`;
}

let current;
const server = createServer((req, res) => {
  const path = req.url.split("?")[0];
  if (path == "/ota_update") {
    req.resume().on("end", () => setTimeout(() => res.writeHead(current.upload.status).end(), current.upload.delay));
    return;
  }
  if (path.endsWith(".json") || path.startsWith("/api/")) {
    res.writeHead(api[path] ? 200 : 500, { "Content-Type": "application/json" }).end(JSON.stringify(api[path]));
    return;
  }
  if (types[path]) {
    res.writeHead(200, { "Content-Type": types[path], "Content-Encoding": "gzip" });
    res.end(readFileSync(new URL(`${path.slice(1)}.gz`, dist)));
    return;
  }
  const html = gunzipSync(readFileSync(new URL("index.html.gz", dist))).toString();
  res.writeHead(200, { "Content-Type": "text/html" });
  res.end(html.replace("<head>", () => "<head>" + pageSetup(current)));
});
await new Promise(resolve => server.listen(0, "127.0.0.1", resolve));

let failed = false;
for (current of checks) {
  const { stdout } = await run(
    chrome,
    [
      "--headless",
      "--no-sandbox",
      "--disable-gpu",
      "--virtual-time-budget=5000",
      "--dump-dom",
      `http://127.0.0.1:${server.address().port}${current.page}`
    ],
    { timeout: 60000, maxBuffer: 1 << 26 }
  );
  // without the injected script, which contains some of the expected texts
  const dom = stdout.replace(/<script>[^]*?<\/script>/, "");
  const error = dom.match(/<html[^>]* data-error="([^"]*)"/);
  const ok = !error && dom.includes("navbar") && dom.includes(current.expected);
  console.log(`${ok ? "ok  " : "FAIL"} ${current.name || current.page}${error ? ": " + error[1] : ""}`);
  failed ||= !ok;
}
server.close();
process.exit(failed ? 1 : 0);
