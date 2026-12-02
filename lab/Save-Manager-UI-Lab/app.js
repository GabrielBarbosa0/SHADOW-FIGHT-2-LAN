const $ = (selector) => document.querySelector(selector);
const $$ = (selector) => [...document.querySelectorAll(selector)];

const presets = {
  "Campanha normal": { base: "Campanha nova", level: 1, money: false, gems: false, energy: false, orbs: false, equipment: "Shadow inicial", summary: "Campanha limpa, nível 1 e recursos padrão." },
  "Campanha rica": { base: "Campanha nova", level: 1, money: true, gems: true, energy: true, orbs: false, equipment: "Shadow inicial", summary: "Campanha nova com moedas, gemas e energia elevadas." },
  "Campanha máxima": { base: "Campanha nova", level: 52, money: true, gems: true, energy: true, orbs: true, equipment: "Shadow inicial", summary: "Nível máximo, recursos elevados e equipamento inicial." },
  "Titã no início": { base: "Campanha nova", level: 52, money: true, gems: true, energy: true, orbs: true, equipment: "Equipamento do Titã", summary: "Campanha nova no nível 52 com o conjunto do Titã." },
  "Save completo original": { base: "Save completo original", level: 52, money: true, gems: true, energy: true, orbs: true, equipment: "Equipamento do Titã", summary: "Perfil original completo, mapas e batalhas preservados." }
};

let selectedEquipment = "Shadow inicial";
let generated = false;
let toastTimer;

// Ícone oficial Spider do pacote @lucide/lab 0.22.0 (ISC).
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

function renderIcons(root = document) {
  lucide.createIcons({ icons: lucideLabIcons, root });
  lucide.createIcons({ root });
}

function showToast(message) {
  const toast = $("#toast");
  toast.textContent = message;
  toast.classList.add("is-visible");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => toast.classList.remove("is-visible"), 2300);
}

function addLog(message) {
  const now = new Date().toLocaleTimeString("pt-BR", { hour12: false });
  $("#log-tab").insertAdjacentHTML("beforeend", `<p><time>${now}</time><span>${message}</span></p>`);
}

function selectEquipment(name) {
  selectedEquipment = name;
  $$(".equipment-card").forEach((card) => card.classList.toggle("is-selected", card.dataset.equipment === name));
  $("#equipment-label").textContent = name.toUpperCase();
}

function syncResource(toggleId, inputId) {
  const toggle = $(`#${toggleId}`);
  const resource = toggle.closest(".resource");
  if (inputId) $(`#${inputId}`).disabled = !toggle.checked;
  resource.classList.toggle("is-disabled", !toggle.checked);
}

function updateCampaignHelp() {
  $("#campaign-help").textContent = $("#base-profile").value === "Campanha nova"
    ? "Mantém o tutorial e inicia a campanha no Ato 1."
    : "Mantém mapas e batalhas do perfil original do Titã.";
}

function setValidation(valid) {
  const state = $("#validation-state");
  state.classList.toggle("is-valid", valid);
  state.innerHTML = valid
    ? '<i data-lucide="circle-check" class="icon"></i> SAVE VALIDADO'
    : '<i data-lucide="triangle-alert" class="icon"></i> AINDA NÃO GERADO';
  renderIcons(state);
}

function markDirty() {
  generated = false;
  setValidation(false);
}

function applyPreset() {
  const preset = presets[$("#preset-select").value];
  $("#base-profile").value = preset.base;
  $("#level-range").value = preset.level;
  $("#level-output").value = preset.level;
  [["money-toggle", "money", preset.money], ["gems-toggle", "gems", preset.gems], ["energy-toggle", null, preset.energy], ["orbs-toggle", "orbs", preset.orbs]].forEach(([toggleId, inputId, value]) => {
    $(`#${toggleId}`).checked = value;
    syncResource(toggleId, inputId);
  });
  selectEquipment(preset.equipment);
  $("#preset-summary").textContent = preset.summary;
  updateCampaignHelp();
  generated = false;
  setValidation(false);
  showToast(`Preset carregado: ${$("#preset-select").value}`);
}

function generateSave() {
  generated = true;
  setValidation(true);
  $("#preview-tab").innerHTML = `<div class="summary-grid"><div><small>BASE</small><strong>${$("#base-profile").value}</strong></div><div><small>NÍVEL</small><strong>${$("#level-range").value} / 52</strong></div><div><small>EQUIPAMENTO</small><strong>${selectedEquipment}</strong></div><div><small>VALIDAÇÃO</small><strong>SHA-256 confirmado</strong></div><div><small>MOEDAS</small><strong>${$("#money-toggle").checked ? $("#money").value : "0"}</strong></div><div><small>GEMAS</small><strong>${$("#gems-toggle").checked ? $("#gems").value : "50"}</strong></div><div><small>ENERGIA</small><strong>${$("#energy-toggle").checked ? "Infinita" : "Padrão"}</strong></div><div><small>ORBES</small><strong>${$("#orbs-toggle").checked ? $("#orbs").value : "0"}</strong></div></div>`;
  addLog("users.xml gerado e relido com sucesso.");
  addLog("Estrutura e hash SHA-256 validados.");
  showToast("Save gerado e validado.");
  setState("generated");
}

function setDeviceBadge(text, className) {
  $("#device-badge").className = `status-badge ${className}`;
  $("#device-badge-text").textContent = text;
}

function setState(state) {
  $("#state-select").value = state;
  const connected = state !== "disconnected" && state !== "error";
  $("#backup-save").disabled = !connected || state === "applying";
  $("#apply-save").disabled = !connected || state === "applying";
  $("#refresh-device").disabled = state === "applying";
  if (state === "disconnected") {
    setDeviceBadge("SEM APARELHO", "");
    $("#device-name").textContent = "Nenhum aparelho autorizado";
    $("#device-copy").textContent = "Conecte um aparelho e autorize a depuração USB.";
  } else if (state === "applying") {
    setDeviceBadge("APLICANDO SAVE", "is-busy");
    $("#device-name").textContent = "MuMu Player · 127.0.0.1:5555";
    $("#device-copy").textContent = "Backup concluído · enviando users.xml...";
  } else if (state === "error") {
    setDeviceBadge("FALHA NO ADB", "is-error");
    $("#device-name").textContent = "MuMu Player · conexão perdida";
    $("#device-copy").textContent = "O aparelho deixou de responder durante a operação.";
  } else {
    setDeviceBadge(state === "generated" ? "SAVE VALIDADO" : "ADB CONECTADO", "is-online");
    $("#device-name").textContent = "MuMu Player · 127.0.0.1:5555";
    $("#device-copy").textContent = state === "backup" ? "Backup salvo em backups/2026-12-02_143015/." : "Aparelho autorizado e pronto para receber o save.";
  }
  if (state === "generated") setValidation(true);
}

$("#apply-preset").addEventListener("click", applyPreset);
$("#preset-select").addEventListener("change", applyPreset);
$("#level-range").addEventListener("input", (event) => { $("#level-output").value = event.target.value; markDirty(); });
$("#base-profile").addEventListener("change", () => { updateCampaignHelp(); markDirty(); });
$$(["#money-toggle", "#gems-toggle", "#energy-toggle", "#orbs-toggle"].join(",")).forEach((toggle) => toggle.addEventListener("change", () => { syncResource(toggle.id, { "money-toggle": "money", "gems-toggle": "gems", "orbs-toggle": "orbs" }[toggle.id]); markDirty(); }));
$$(["#money", "#gems", "#orbs"].join(",")).forEach((input) => input.addEventListener("input", markDirty));
$$(".equipment-card").forEach((card) => card.addEventListener("click", () => { selectEquipment(card.dataset.equipment); markDirty(); }));
$("#generate-save").addEventListener("click", generateSave);
$("#backup-save").addEventListener("click", () => { setState("backup"); addLog("Save atual copiado e validado sem substituir o perfil."); showToast("Backup do save atual concluído."); });
$("#apply-save").addEventListener("click", () => { if (!generated) generateSave(); $("#confirm-modal").hidden = false; });
$$('[data-close-modal]').forEach((button) => button.addEventListener("click", () => { $("#confirm-modal").hidden = true; }));
$("#confirm-apply").addEventListener("click", () => { $("#confirm-modal").hidden = true; setState("applying"); addLog("Backup automático iniciado antes da substituição."); showToast("Fazendo backup e aplicando save..."); setTimeout(() => { setState("connected"); addLog("Save aplicado e jogo iniciado no aparelho."); showToast("Save aplicado com sucesso."); }, 1500); });
$("#refresh-device").addEventListener("click", () => { $("#refresh-device .icon").animate([{ transform: "rotate(0)" }, { transform: "rotate(360deg)" }], { duration: 500 }); setTimeout(() => { setState("connected"); addLog("1 aparelho ADB autorizado encontrado."); showToast("Lista de aparelhos atualizada."); }, 450); });
$$('.tab').forEach((tab) => tab.addEventListener("click", () => { $$('.tab').forEach((item) => item.classList.toggle("is-active", item === tab)); $("#preview-tab").classList.toggle("is-active", tab.dataset.tab === "preview"); $("#log-tab").classList.toggle("is-active", tab.dataset.tab === "log"); }));
$("#state-select").addEventListener("change", (event) => setState(event.target.value));
$("#scale-range").addEventListener("input", (event) => { document.documentElement.style.setProperty("--window-scale", event.target.value / 100); $("#scale-output").value = `${event.target.value}%`; });
$("#reset-lab").addEventListener("click", () => { $("#preset-select").value = "Campanha máxima"; $("#scale-range").value = 86; $("#scale-output").value = "86%"; document.documentElement.style.setProperty("--window-scale", .86); applyPreset(); setState("connected"); showToast("Laboratório restaurado."); });

applyPreset();
setState("connected");
renderIcons();
