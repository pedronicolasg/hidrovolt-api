(() => {
  const SERIES = [
    ["irradiance", 1100, "#e59b00", "irradiância (0–1100 W/m²)"],
    ["panel_w", 110, "#0268ca", "potência do painel (0–110 W)"],
    ["soc", 100, "#1a8a4a", "carga real da bateria (0–100%)"],
  ];

  const section = document.createElement("section");
  section.id = "sim";
  section.style.cssText =
    "max-width:62rem;margin:1rem auto;padding:1rem;border:2px dashed #0268ca;" +
    "border-radius:10px;background:#fff;font:14px system-ui;color:#1c294b";
  section.innerHTML =
    "<b>Simulação</b> · clima real NASA POWER, hardware emulado" +
    '<div style="margin:.4rem 0">Aguardando o servidor…</div>' +
    '<canvas width="960" height="180" style="width:100%"></canvas>' +
    "<small>" +
    SERIES.map(([, , color, label]) => `<span style="color:${color}">■</span> ${label}`).join(" ") +
    "</small>";
  document.querySelector("main").before(section);

  for (const pill of document.querySelectorAll(".pill")) {
    if (pill.textContent === "telemetria real") pill.textContent = "emulado";
  }

  const status = section.querySelector("div");
  const canvas = section.querySelector("canvas");
  const context = canvas.getContext("2d");
  const format = (value, digits = 0) => value.toFixed(digits).replace(".", ",");

  async function refresh() {
    let data;
    try {
      data = await (await fetch("/api/sim")).json();
    } catch {
      status.textContent = "Aguardando o servidor (pode levar cerca de 1 minuto para acordar)…";
      return;
    }

    status.textContent =
      `${data.time} · sol ${format(data.irradiance)} W/m² · ar ${format(data.temperature, 1)} °C` +
      ` · painel ${format(data.panel_w, 1)} W (disponível ${format(data.available_w, 1)} W)` +
      ` · bateria real ${format(data.soc)}% · bomba ${data.pump_on ? "ligada" : "desligada"}`;

    context.clearRect(0, 0, canvas.width, canvas.height);
    for (const [key, max, color] of SERIES) {
      context.beginPath();
      context.strokeStyle = color;
      context.lineWidth = 2;
      data.curve.forEach((point, i) => {
        const y = canvas.height - 2 - (point[key] / max) * (canvas.height - 4);
        context.lineTo((i * canvas.width) / 287, y);
      });
      context.stroke();
    }
  }

  refresh();
  setInterval(refresh, 2000);
})();
