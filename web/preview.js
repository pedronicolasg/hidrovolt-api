(() => {
  const SERIES = [
    ["irradiance", 1100, "#8a5a00", "Irradiância (W/m²)"],
    ["panel_w", 110, "#0269cb", "Potência do painel (W)"],
    ["soc", 100, "#0b7a55", "Carga real da bateria (%)"],
  ];
  const root = document.documentElement;
  root.dataset.sim = "true";

  const style = document.createElement("style");
  style.textContent = `
    #sim-slot .chart path { fill: none; }
    #sim-slot .chart svg { height: 9rem; }
    #sim-slot .legend { display: flex; flex-wrap: wrap; gap: .4rem 1.25rem; }
    #sim-slot .legend span::before { content: ""; display: inline-block; width: 1rem; height: .25rem;
      border-radius: 9px; background: currentColor; vertical-align: middle; margin-right: .4rem; }`;
  document.head.append(style);

  const slot = document.getElementById("sim-slot");
  slot.innerHTML =
    '<div class="head"><h2>Um dia na simulação</h2><p>Clima real do NASA POWER, hardware emulado</p></div>' +
    '<div class="chart"><p id="sim-status" class="skel">Aguardando o servidor…</p>' +
    '<svg class="skel" viewBox="0 0 287 100" preserveAspectRatio="none" role="img" aria-label="Irradiância, potência e carga ao longo do tempo simulado">' +
    SERIES.map(([, , color]) => `<path class="stroke" stroke="${color}"/>`).join("") +
    '</svg><p class="legend">' +
    SERIES.map(([, , color, label]) => `<span style="color:${color}">${label}</span>`).join("") +
    "</p></div>";
  slot.hidden = false;
  document.getElementById("source").textContent = "Emulado";

  const status = document.getElementById("sim-status");
  const paths = slot.querySelectorAll("path");
  const number = (value, digits = 0) =>
    new Intl.NumberFormat("pt-BR", { minimumFractionDigits: digits, maximumFractionDigits: digits }).format(value);

  async function refresh() {
    try {
      const data = await (await fetch("/api/sim")).json();
      const [hour, minute] = data.time.split(" ")[1].split(":").map(Number);
      root.dataset.clock = data.time.split(" ")[1];
      const dayFraction = Math.min(1, Math.max(0, (hour + minute / 60 - 6) / 12));
      root.style.setProperty("--sun-x", dayFraction.toFixed(3));
      root.style.setProperty("--level", Math.min(1, data.irradiance / 950).toFixed(3));

      for (const node of slot.querySelectorAll(".skel")) node.classList.remove("skel");
      status.textContent =
        `${data.time}: sol a ${number(data.irradiance)} W/m², ar a ${number(data.temperature, 1)} °C, ` +
        `painel entregando ${number(data.panel_w, 1)} de ${number(data.available_w, 1)} W disponíveis, ` +
        `bateria real em ${number(data.soc)}% e bomba ${data.pump_on ? "ligada" : "desligada"}.`;

      SERIES.forEach(([key, max], i) => {
        const points = data.curve.map((point, i) => `${(i * 287) / (data.curve.length - 1 || 1)} ${98 - (point[key] / max) * 96}`);
        paths[i].setAttribute("d", points.length > 1 ? "M" + points.join("L") : "");
      });
    } catch {
      status.textContent = "Aguardando o servidor. Ele pode levar cerca de 1 minuto para acordar…";
    }
    setTimeout(refresh, 2000);
  }

  refresh();
})();
