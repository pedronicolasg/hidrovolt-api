// Gera o site estático da Vercel a partir do mesmo painel embarcado no firmware.
import { copyFileSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";

const root = new URL("../", import.meta.url);
const dist = new URL("web/dist/", root);

mkdirSync(dist, { recursive: true });
const html = readFileSync(new URL("main/http/index.html", root), "utf8");
writeFileSync(
  new URL("index.html", dist),
  html.replace("</body>", '<script src="preview.js"></script></body>'),
);
copyFileSync(new URL("web/preview.js", root), new URL("preview.js", dist));
for (const file of ["icon-192.png", "icon-512.png", "manifest.webmanifest", "sw.js"]) {
  copyFileSync(new URL("main/http/" + file, root), new URL(file, dist));
}
console.log("Site gerado em web/dist");
