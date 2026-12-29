// Serves dist/*.gz like the firmware does and opens the pages in headless
// Chrome. Fails if a page stays blank. Run after the firmware build.
import { execFile } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { createServer } from "node:http";
import { promisify } from "node:util";

const run = promisify(execFile);
const dist = new URL("./dist/", import.meta.url);
const types = {
  "/main.js": "application/javascript",
  "/main.css": "text/css",
  "/favicon.ico": "image/x-icon"
};
// Text that must be in the rendered page; /settings redirects to the login
const pages = {
  "/": "navbar",
  "/about": "list-group-item",
  "/login": 'type="password"',
  "/settings": 'type="password"'
};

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

const server = createServer((req, res) => {
  const path = req.url.split("?")[0];
  if (path.endsWith(".json") || path.startsWith("/api/")) {
    res.writeHead(500).end();
    return;
  }
  const file = types[path] ? path.slice(1) : "index.html";
  res.writeHead(200, {
    "Content-Type": types[path] || "text/html",
    "Content-Encoding": "gzip"
  });
  res.end(readFileSync(new URL(`${file}.gz`, dist)));
});
await new Promise(resolve => server.listen(0, "127.0.0.1", resolve));

let failed = false;
for (const [page, expected] of Object.entries(pages)) {
  const { stdout } = await run(
    chrome,
    [
      "--headless",
      "--no-sandbox",
      "--disable-gpu",
      "--virtual-time-budget=5000",
      "--dump-dom",
      `http://127.0.0.1:${server.address().port}${page}`
    ],
    { timeout: 60000, maxBuffer: 1 << 26 }
  );
  const ok = stdout.includes("navbar") && stdout.includes(expected);
  console.log(`${ok ? "ok  " : "FAIL"} ${page}`);
  failed ||= !ok;
}
server.close();
process.exit(failed ? 1 : 0);
