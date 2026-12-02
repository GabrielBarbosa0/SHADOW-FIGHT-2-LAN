const $ = (selector) => document.querySelector(selector);
const $$ = (selector) => [...document.querySelectorAll(selector)];

let appState = null;
let selectedBuildId = "";
let pollInFlight = false;
let toastTimer;
let previousStatus = "";

function renderIcons(root = document) {
  if (window.lucide) window.lucide.createIcons({ root });
}

function showToast(message) {
  const toast = $("#toast");
  toast.textContent = message;
  toast.classList.add("is-visible");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => toast.classList.remove("is-visible"), 2600);
}

async function api(path, options = {}) {
  const response = await fetch(path, {
    method: options.method || "GET",
    headers: { "Content-Type": "application/json" },
    body: options.body ? JSON.stringify(options.body) : undefined,
    cache: "no-store"
  });
  const payload = await response.json();
  if (!response.ok) {
    if (payload.state) render(payload.state);
    throw new Error(payload.error || `Falha HTTP ${response.status}`);
  }
  return payload;
}

function createIcon(name) {
  const icon = document.createElement("i");
  icon.className = "icon";
  icon.dataset.lucide = name;
  return icon;
}

function renderDevices(devices) {
  const grid = $("#device-grid");
  grid.replaceChildren();
  devices.forEach((device) => {
    const card = document.createElement("article");
    card.className = `device-card ${device.connected ? "is-connected" : "is-offline"}`;

    const iconCircle = document.createElement("span");
    iconCircle.className = "device-icon";
    iconCircle.append(createIcon("smartphone"));

    const copy = document.createElement("div");
    const label = document.createElement("small");
    label.textContent = `INSTÂNCIA ${device.index}`;
    const name = document.createElement("strong");
    name.textContent = device.name;
    const serial = document.createElement("span");
    serial.textContent = device.serial;
    copy.append(label, name, serial);

    const state = document.createElement("b");
    state.className = "device-state";
    state.append(createIcon(device.connected ? "circle-check" : "circle-x"));
    const stateLabel = document.createElement("span");
    stateLabel.textContent = device.connected ? "CONECTADA" : device.state.toUpperCase();
    state.append(stateLabel);
    card.append(iconCircle, copy, state);
    grid.append(card);
  });
  renderIcons(grid);
}

function selectedBuild() {
  return appState?.builds.find((build) => build.id === selectedBuildId) || null;
}

function renderBuilds(builds, installing) {
  const list = $("#build-list");
  list.replaceChildren();
  $("#build-count").textContent = `${builds.length} ${builds.length === 1 ? "APK" : "APKs"}`;
  $("#empty-builds").hidden = builds.length > 0;

  const selectedStillExists = builds.some((build) => build.id === selectedBuildId);
  if (!selectedStillExists) selectedBuildId = builds[0]?.id || "";
  if (installing && appState.install.build_id) selectedBuildId = appState.install.build_id;

  builds.forEach((build) => {
    const button = document.createElement("button");
    button.type = "button";
    button.className = `build-row${build.id === selectedBuildId ? " is-selected" : ""}`;
    button.setAttribute("role", "radio");
    button.setAttribute("aria-checked", String(build.id === selectedBuildId));
    button.disabled = installing;

    const nameCell = document.createElement("span");
    nameCell.className = "build-name";
    nameCell.append(createIcon(build.newest ? "badge-check" : "package"));
    const nameCopy = document.createElement("span");
    const name = document.createElement("strong");
    name.textContent = build.name;
    const rank = document.createElement("small");
    rank.textContent = build.newest ? "MAIS RECENTE" : "BUILD ANTERIOR";
    nameCopy.append(name, rank);
    nameCell.append(nameCopy);

    const file = document.createElement("span");
    file.className = "build-file";
    file.textContent = build.file;
    const size = document.createElement("span");
    size.className = "build-size";
    size.textContent = build.size;
    const date = document.createElement("span");
    date.className = "build-date";
    date.textContent = build.modified;
    button.append(nameCell, file, size, date);
    button.addEventListener("click", () => {
      selectedBuildId = build.id;
      renderBuilds(appState.builds, appState.status === "installing");
      renderSelection();
    });
    list.append(button);
  });
  renderIcons(list);
}

function renderSelection() {
  const build = selectedBuild();
  $("#selected-build-name").textContent = build ? build.name.toUpperCase() : "NENHUMA BUILD";
  $("#selected-file").textContent = build ? build.file : "Selecione um APK";
  $("#selected-meta").textContent = build ? `${build.size} · ${build.modified}` : "—";
  $("#modal-file").textContent = build ? build.file : "Nenhuma build selecionada";
}

function renderBadge(state) {
  const badge = $("#app-status");
  let text = "INSTALADOR PRONTO";
  let className = "";
  if (state.status === "installing") {
    text = "INSTALAÇÃO EM ANDAMENTO";
    className = "is-busy";
  } else if (state.status === "success") {
    text = "INSTALAÇÃO CONCLUÍDA";
    className = "is-online";
  } else if (!state.adb_available) {
    text = "ADB NÃO ENCONTRADO";
    className = "is-error";
  } else if (state.builds.length === 0) {
    text = "NENHUMA BUILD";
    className = "is-error";
  } else if (state.devices.every((device) => device.connected)) {
    text = "2 INSTÂNCIAS PRONTAS";
    className = "is-online";
  } else {
    text = "INSTÂNCIA DESCONECTADA";
    className = "is-error";
  }
  badge.className = `status-pill ${className}`;
  $("#app-status-text").textContent = text;
}

function renderSteps(steps) {
  const container = $("#install-steps");
  container.replaceChildren();
  steps.forEach((step, index) => {
    const article = document.createElement("article");
    article.className = step.state === "pending" ? "" : `is-${step.state}`;
    const number = document.createElement("span");
    number.textContent = String(index + 1);
    const copy = document.createElement("div");
    const label = document.createElement("small");
    label.textContent = `MUMU ${index + 1}`;
    const status = document.createElement("strong");
    status.textContent = step.label;
    copy.append(label, status);
    const iconName = step.state === "running" ? "loader-circle" : step.state === "done" ? "circle-check" : step.state === "error" ? "circle-x" : "circle-dashed";
    article.append(number, copy, createIcon(iconName));
    container.append(article);
  });
  renderIcons(container);
}

function renderLog(logs) {
  const log = $("#activity-log");
  const atBottom = log.scrollHeight - log.scrollTop - log.clientHeight < 24;
  log.replaceChildren();
  logs.forEach((entry) => {
    const row = document.createElement("p");
    const time = document.createElement("time");
    time.textContent = entry.time;
    const message = document.createElement("span");
    message.textContent = entry.message;
    row.append(time, message);
    log.append(row);
  });
  if (atBottom) log.scrollTop = log.scrollHeight;
}

function render(state) {
  appState = state;
  const installing = state.status === "installing";
  renderDevices(state.devices);
  renderBuilds(state.builds, installing);
  renderSelection();
  renderBadge(state);
  renderSteps(state.install.steps);
  renderLog(state.logs);
  $("#progress-fill").style.width = `${state.install.progress}%`;
  $("#activity-summary").textContent = state.status_message;
  $("#refresh-all").disabled = installing;
  $("#install-build").disabled = installing || !state.ready || !selectedBuild();

  if (previousStatus && state.status !== previousStatus) {
    if (state.status === "success") showToast("Build instalada nas duas instâncias.");
    if (state.status === "error") showToast(state.status_message);
  }
  previousStatus = state.status;
}

async function pollState() {
  if (pollInFlight) return;
  pollInFlight = true;
  try {
    render(await api("/api/state"));
  } catch (error) {
    $("#activity-summary").textContent = error.message;
  } finally {
    pollInFlight = false;
  }
}

$("#refresh-all").addEventListener("click", async () => {
  const button = $("#refresh-all");
  button.disabled = true;
  try {
    render(await api("/api/refresh", { method: "POST", body: {} }));
    showToast("Builds e instâncias atualizadas.");
  } catch (error) {
    showToast(error.message);
  } finally {
    button.disabled = false;
  }
});

$("#install-build").addEventListener("click", () => {
  if (!selectedBuild()) return;
  renderSelection();
  $("#confirm-modal").hidden = false;
});

$$('[data-close-modal]').forEach((element) => element.addEventListener("click", () => {
  $("#confirm-modal").hidden = true;
}));

$("#confirm-install").addEventListener("click", async () => {
  const build = selectedBuild();
  if (!build) return;
  $("#confirm-modal").hidden = true;
  try {
    render(await api("/api/install", {
      method: "POST",
      body: { build_id: build.id, confirmed: true }
    }));
    showToast("Instalação iniciada.");
  } catch (error) {
    showToast(error.message);
  }
});

document.addEventListener("keydown", (event) => {
  if (event.key === "Escape") $("#confirm-modal").hidden = true;
});

renderIcons();
pollState();
setInterval(pollState, 700);
