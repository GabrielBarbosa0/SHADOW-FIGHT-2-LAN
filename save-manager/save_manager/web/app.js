const $ = (selector) => document.querySelector(selector);
const $$ = (selector) => [...document.querySelectorAll(selector)];

const presets = [
  { base: 0, level: 1, money: false, gems: false, energy: false, orbs: false, equipment: "initial", summary: "Campanha limpa, nivel 1 e recursos padrao." },
  { base: 0, level: 1, money: true, gems: true, energy: true, orbs: false, equipment: "initial", summary: "Campanha nova com moedas, gemas e energia elevadas." },
  { base: 0, level: 52, money: true, gems: true, energy: true, orbs: true, equipment: "initial", summary: "Nivel maximo, recursos elevados e equipamento inicial." },
  { base: 0, level: 52, money: true, gems: true, energy: true, orbs: true, equipment: "titan", summary: "Campanha nova no nivel 52 com o conjunto do Tita." },
  { base: 1, level: 52, money: true, gems: true, energy: true, orbs: true, equipment: "titan", summary: "Perfil original completo, mapas e batalhas preservados." }
];

const lucideLabIcons = {
  Spider: [
    ["path", { d: "M10 5v1" }], ["path", { d: "M14 6V5" }],
    ["path", { d: "M10 10.4V8a2 2 0 1 1 4 0v2.4" }],
    ["path", { d: "M7 15H4l-2 2.5" }], ["path", { d: "M7.42 17 5 20l1 2" }],
    ["path", { d: "m8 12-4-1-2-3" }], ["path", { d: "M9 11 5.5 6 7 2" }],
    ["path", { d: "M8 18a5 5 0 1 1 8 0s-2 3-4 4c-2-1-4-4-4-4" }],
    ["path", { d: "m15 11 3.5-5L17 2" }], ["path", { d: "m16 12 4-1 2-3" }],
    ["path", { d: "M17 15h3l2 2.5" }], ["path", { d: "M16.57 17 19 20l-1 2" }]
  ]
};

let selectedEquipment = "initial";
let lastState = null;
let generatedConfig = null;
let toastTimer;

function renderIcons(root = document) {
  lucide.createIcons({ icons: lucideLabIcons, root });
  lucide.createIcons({ root });
}

function showToast(message, isError = false) {
  const toast = $("#toast");
  toast.textContent = message;
  toast.classList.toggle("is-error", isError);
  toast.classList.add("is-visible");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => toast.classList.remove("is-visible"), isError ? 4200 : 2600);
}

function parseAmount(id) {
  const raw = $(id).value.replace(/[^0-9]/g, "");
  if (!raw) throw new Error("Preencha todos os valores numericos ativos.");
  return Number(raw);
}

function currentConfig() {
  return {
    base_profile: $("#base-profile").selectedIndex === 1 ? "titan_complete" : "fresh",
    level: Number($("#level-range").value),
    rich_money: $("#money-toggle").checked,
    money: parseAmount("#money"),
    rich_gems: $("#gems-toggle").checked,
    gems: parseAmount("#gems"),
    unlimited_energy: $("#energy-toggle").checked,
    rich_orbs: $("#orbs-toggle").checked,
    orbs: parseAmount("#orbs"),
    equipment: selectedEquipment
  };
}

async function request(path, body = null) {
  const response = await fetch(path, {
    method: body === null ? "GET" : "POST",
    headers: body === null ? {} : { "Content-Type": "application/json" },
    body: body === null ? undefined : JSON.stringify(body)
  });
  const data = await response.json();
  if (!response.ok) {
    if (data.state) renderState(data.state);
    throw new Error(data.error || `Falha HTTP ${response.status}.`);
  }
  return data;
}

function selectedSerial() {
  return $("#device-select").value;
}

function setBadge(text, className = "") {
  $("#device-badge").className = `status-badge ${className}`.trim();
  $("#device-badge-text").textContent = text;
}

function updateDevices(devices) {
  const select = $("#device-select");
  const previous = select.value;
  select.replaceChildren();
  if (!devices.length) {
    select.add(new Option("Nenhum aparelho ADB autorizado", ""));
    return;
  }
  devices.forEach((device) => select.add(new Option(device.label, device.serial)));
  if (devices.some((device) => device.serial === previous)) select.value = previous;
}

function setValidation(valid) {
  const element = $("#validation-state");
  element.classList.toggle("is-valid", valid);
  element.replaceChildren();
  const icon = document.createElement("i");
  icon.className = "icon";
  icon.dataset.lucide = valid ? "circle-check" : "triangle-alert";
  element.append(icon, document.createTextNode(valid ? " SAVE VALIDADO" : " AINDA NAO GERADO"));
  renderIcons(element);
}

function summaryItem(label, value) {
  const item = document.createElement("div");
  const small = document.createElement("small");
  const strong = document.createElement("strong");
  small.textContent = label;
  strong.textContent = value;
  item.append(small, strong);
  return item;
}

function renderSummary(summary) {
  if (!summary) return;
  const formatter = new Intl.NumberFormat("pt-BR");
  const equipmentLabel = document.querySelector(`.equipment-card[data-equipment="${selectedEquipment}"]`)?.dataset.label || selectedEquipment;
  const grid = document.createElement("div");
  grid.className = "summary-grid";
  [
    ["NIVEL", `${summary.level} / 52`],
    ["MOEDAS", formatter.format(summary.money)],
    ["GEMAS", formatter.format(summary.gems)],
    ["ENERGIA", summary.unlimited_energy ? "Infinita" : "Padrao"],
    ["EQUIPAMENTO", equipmentLabel],
    ["ARMA", summary.weapon],
    ["ITENS NO XML", String(summary.item_count)],
    ["SHA-256", summary.sha256]
  ].forEach(([label, value]) => grid.append(summaryItem(label, value)));
  $("#preview-tab").replaceChildren(grid);
  setValidation(true);
}

function renderLogs(logs) {
  const container = $("#log-tab");
  container.replaceChildren();
  logs.forEach((entry) => {
    const line = document.createElement("p");
    const time = document.createElement("time");
    const text = document.createElement("span");
    time.textContent = entry.time;
    text.textContent = entry.message;
    line.append(time, text);
    container.append(line);
  });
  container.scrollTop = container.scrollHeight;
}

function renderState(state) {
  lastState = state;
  const busy = ["refreshing", "generating", "backing_up", "applying"].includes(state.status);
  updateDevices(state.devices || []);
  const hasDevice = (state.devices || []).length > 0;
  $("#refresh-device").disabled = busy;
  $("#generate-save").disabled = busy;
  $("#backup-save").disabled = busy || !hasDevice;
  $("#apply-save").disabled = busy || !hasDevice;
  $("#device-select").disabled = busy || !hasDevice;
  $("#device-copy").textContent = state.status_message;
  if (state.status === "error") setBadge("FALHA NA OPERACAO", "is-error");
  else if (busy) setBadge("OPERACAO EM ANDAMENTO", "is-busy");
  else if (hasDevice) setBadge("ADB CONECTADO", "is-online");
  else setBadge("SEM APARELHO");
  renderLogs(state.logs || []);
  if (state.summary) renderSummary(state.summary);
}

function markDirty() {
  generatedConfig = null;
  setValidation(false);
}

function selectEquipment(key) {
  selectedEquipment = key;
  $$(".equipment-card").forEach((card) => card.classList.toggle("is-selected", card.dataset.equipment === key));
  const card = document.querySelector(`.equipment-card[data-equipment="${key}"]`);
  $("#equipment-label").textContent = (card?.dataset.label || key).toUpperCase();
}

function syncResource(toggleId, inputId) {
  const toggle = $(`#${toggleId}`);
  toggle.closest(".resource").classList.toggle("is-disabled", !toggle.checked);
  if (inputId) $(`#${inputId}`).disabled = !toggle.checked;
}

function updateCampaignHelp() {
  $("#campaign-help").textContent = $("#base-profile").selectedIndex === 0
    ? "Mantem o tutorial e inicia a campanha no Ato 1."
    : "Mantem mapas e batalhas do perfil original do Tita.";
}

function applyPreset() {
  const preset = presets[$("#preset-select").selectedIndex];
  $("#base-profile").selectedIndex = preset.base;
  $("#level-range").value = preset.level;
  $("#level-output").value = preset.level;
  [["money-toggle", "money", preset.money], ["gems-toggle", "gems", preset.gems], ["energy-toggle", null, preset.energy], ["orbs-toggle", "orbs", preset.orbs]].forEach(([toggleId, inputId, value]) => {
    $(`#${toggleId}`).checked = value;
    syncResource(toggleId, inputId);
  });
  selectEquipment(preset.equipment);
  $("#preset-summary").textContent = preset.summary;
  updateCampaignHelp();
  markDirty();
}

async function runAction(action, successMessage) {
  try {
    const state = await action();
    renderState(state);
    showToast(successMessage);
    return state;
  } catch (error) {
    showToast(error.message, true);
    return null;
  }
}

async function refreshDevices() {
  await runAction(() => request("/api/devices/refresh", {}), "Lista de aparelhos atualizada.");
}

$("#apply-preset").addEventListener("click", () => { applyPreset(); showToast("Preset carregado."); });
$("#preset-select").addEventListener("change", applyPreset);
$("#level-range").addEventListener("input", (event) => { $("#level-output").value = event.target.value; markDirty(); });
$("#base-profile").addEventListener("change", () => { updateCampaignHelp(); markDirty(); });
[["money-toggle", "money"], ["gems-toggle", "gems"], ["energy-toggle", null], ["orbs-toggle", "orbs"]].forEach(([toggleId, inputId]) => {
  $(`#${toggleId}`).addEventListener("change", () => { syncResource(toggleId, inputId); markDirty(); });
});
[$("#money"), $("#gems"), $("#orbs")].forEach((input) => input.addEventListener("input", markDirty));
$$(".equipment-card").forEach((card) => card.addEventListener("click", () => { selectEquipment(card.dataset.equipment); markDirty(); }));
$("#refresh-device").addEventListener("click", refreshDevices);

$("#generate-save").addEventListener("click", async () => {
  try {
    const config = currentConfig();
    const state = await runAction(() => request("/api/generate", config), "Save gerado e validado.");
    if (state) generatedConfig = JSON.stringify(config);
  } catch (error) {
    showToast(error.message, true);
  }
});

$("#backup-save").addEventListener("click", async () => {
  if (!selectedSerial()) return showToast("Selecione um aparelho ADB autorizado.", true);
  await runAction(() => request("/api/backup", { serial: selectedSerial() }), "Backup do save atual concluido.");
});

$("#apply-save").addEventListener("click", () => {
  if (!selectedSerial()) return showToast("Selecione um aparelho ADB autorizado.", true);
  $("#modal-device-name").textContent = $("#device-select").selectedOptions[0].textContent;
  $("#confirm-modal").hidden = false;
  $("#confirm-apply").focus();
});

$$("[data-close-modal]").forEach((element) => element.addEventListener("click", () => { $("#confirm-modal").hidden = true; }));
document.addEventListener("keydown", (event) => { if (event.key === "Escape") $("#confirm-modal").hidden = true; });

$("#confirm-apply").addEventListener("click", async () => {
  try {
    const config = currentConfig();
    $("#confirm-modal").hidden = true;
    const state = await runAction(() => request("/api/apply", { confirmed: true, serial: selectedSerial(), config }), "Save aplicado com sucesso.");
    if (state) generatedConfig = JSON.stringify(config);
  } catch (error) {
    showToast(error.message, true);
  }
});

$("#clear-log").addEventListener("click", async () => {
  await runAction(() => request("/api/logs/clear", {}), "Historico limpo.");
});

$$(".tab").forEach((tab) => tab.addEventListener("click", () => {
  $$(".tab").forEach((item) => item.classList.toggle("is-active", item === tab));
  $("#preview-tab").classList.toggle("is-active", tab.dataset.tab === "preview");
  $("#log-tab").classList.toggle("is-active", tab.dataset.tab === "log");
}));

applyPreset();
renderIcons();
request("/api/state").then(renderState).then(refreshDevices).catch((error) => showToast(error.message, true));
