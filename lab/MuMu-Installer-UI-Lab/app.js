const $ = (selector) => document.querySelector(selector);
const $$ = (selector) => [...document.querySelectorAll(selector)];

const builds = [
  { id: "210", name: "Prot\u00f3tipo 210", file: "shadow-fight-2-lan-prototype-210.apk", size: "128,4 MB", date: "hoje, 17:42", newest: true },
  { id: "209", name: "Prot\u00f3tipo 209", file: "shadow-fight-2-lan-prototype-209.apk", size: "128,2 MB", date: "hoje, 15:18" },
  { id: "208", name: "Prot\u00f3tipo 208", file: "shadow-fight-2-lan-prototype-208.apk", size: "128,2 MB", date: "01/12, 23:06" },
  { id: "207", name: "Prot\u00f3tipo 207", file: "shadow-fight-2-lan-prototype-207.apk", size: "128,1 MB", date: "01/12, 20:41" }
];

let selectedBuild = builds[0];
let currentState = "ready";
let toastTimer;
let sequenceTimers = [];

function renderIcons(root = document) {
  lucide.createIcons({ root });
}

function showToast(message) {
  const toast = $("#toast");
  toast.textContent = message;
  toast.classList.add("is-visible");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => toast.classList.remove("is-visible"), 2300);
}

function clearSequence() {
  sequenceTimers.forEach(clearTimeout);
  sequenceTimers = [];
}

function renderBuilds(empty = false) {
  const list = $("#build-list");
  list.replaceChildren();
  $("#empty-builds").hidden = !empty;
  $("#build-count").textContent = empty ? "0 APKs" : `${builds.length} APKs`;
  if (empty) return;
  builds.forEach((build) => {
    const button = document.createElement("button");
    button.type = "button";
    button.className = `build-row${build.id === selectedBuild.id ? " is-selected" : ""}`;
    button.dataset.id = build.id;
    button.setAttribute("role", "radio");
    button.setAttribute("aria-checked", String(build.id === selectedBuild.id));
    button.innerHTML = `<span class="build-name"><i data-lucide="${build.newest ? "badge-check" : "package"}" class="icon"></i><span><strong>${build.name}</strong><small>${build.newest ? "MAIS RECENTE" : "BUILD ANTERIOR"}</small></span></span><span class="build-file">${build.file}</span><span class="build-size">${build.size}</span><span class="build-date">${build.date}</span>`;
    button.addEventListener("click", () => selectBuild(build.id));
    list.append(button);
  });
  renderIcons(list);
}

function selectBuild(id) {
  if (currentState.startsWith("installing")) return;
  selectedBuild = builds.find((build) => build.id === id) || builds[0];
  renderBuilds(false);
  $("#selected-build-name").textContent = selectedBuild.name.toUpperCase();
  $("#selected-file").textContent = selectedBuild.file;
  $("#selected-meta").textContent = `${selectedBuild.size} \u00b7 ${selectedBuild.date}`;
  $("#modal-file").textContent = selectedBuild.file;
}

function setBadge(text, className) {
  $("#app-status").className = `status-pill ${className}`;
  $("#app-status-text").textContent = text;
}

function setDevice(id, connected) {
  const card = $(id);
  card.classList.toggle("is-connected", connected);
  card.classList.toggle("is-offline", !connected);
  const state = card.querySelector(".device-state");
  state.replaceChildren();
  const icon = document.createElement("i");
  icon.className = "icon";
  icon.dataset.lucide = connected ? "circle-check" : "circle-x";
  const label = document.createElement("span");
  label.textContent = connected ? "CONECTADA" : "DESCONECTADA";
  state.append(icon, label);
  renderIcons(state);
}

function setStep(id, state, label) {
  const step = $(id);
  step.className = state ? `is-${state}` : "";
  step.querySelector("strong").textContent = label;
  const oldIcon = step.querySelector("svg, i.icon");
  const icon = document.createElement("i");
  icon.className = "icon";
  icon.dataset.lucide = state === "running" ? "loader-circle" : state === "done" ? "circle-check" : state === "error" ? "circle-x" : "circle-dashed";
  oldIcon.replaceWith(icon);
  renderIcons(step);
}

function setLog(lines) {
  const log = $("#activity-log");
  log.replaceChildren();
  lines.forEach(([time, message]) => {
    const row = document.createElement("p");
    const timeElement = document.createElement("time");
    const text = document.createElement("span");
    timeElement.textContent = time;
    text.textContent = message;
    row.append(timeElement, text);
    log.append(row);
  });
}

function setState(state, fromControl = true, preserveSequence = false) {
  if (!preserveSequence) clearSequence();
  currentState = state;
  if (fromControl) $("#state-select").value = state;
  const installing = state === "installing-one" || state === "installing-two";
  setDevice("#device-one", true);
  setDevice("#device-two", state !== "one-offline");
  renderBuilds(state === "empty");
  $("#refresh-all").disabled = installing;
  $("#install-build").disabled = installing || state === "one-offline" || state === "empty" || state === "error";

  if (state === "ready") {
    setBadge("2 INST\u00c2NCIAS PRONTAS", "is-online");
    $("#activity-summary").textContent = "Aguardando instala\u00e7\u00e3o";
    $("#progress-fill").style.width = "0%";
    setStep("#step-one", "", "Aguardando"); setStep("#step-two", "", "Aguardando");
    setLog([["17:42:08", "Instalador pronto. Selecione uma build para continuar."]]);
  } else if (state === "one-offline") {
    setBadge("MUMU 2 DESCONECTADO", "is-error");
    $("#activity-summary").textContent = "Conecte as duas inst\u00e2ncias";
    $("#progress-fill").style.width = "0%";
    setStep("#step-one", "", "Pronta"); setStep("#step-two", "error", "Desconectada");
    setLog([["17:42:08", "MuMu 1 encontrado em emulator-5554."], ["17:42:09", "MuMu 2 n\u00e3o respondeu em emulator-5556."]]);
  } else if (state === "empty") {
    setBadge("NENHUMA BUILD", "is-error");
    $("#activity-summary").textContent = "Pasta dist vazia";
    $("#progress-fill").style.width = "0%";
    setStep("#step-one", "", "Aguardando"); setStep("#step-two", "", "Aguardando");
    setLog([["17:42:08", "Nenhum arquivo APK foi encontrado na pasta dist."]]);
  } else if (state === "installing-one") {
    setBadge("INSTALANDO NO MUMU 1", "is-busy");
    $("#activity-summary").textContent = "Etapa 1 de 2";
    $("#progress-fill").style.width = "28%";
    setStep("#step-one", "running", "Instalando APK..."); setStep("#step-two", "", "Aguardando");
    setLog([["17:42:08", `Build: ${selectedBuild.file}`], ["17:42:09", "Enviando APK para emulator-5554..."]]);
  } else if (state === "installing-two") {
    setBadge("INSTALANDO NO MUMU 2", "is-busy");
    $("#activity-summary").textContent = "Etapa 2 de 2";
    $("#progress-fill").style.width = "67%";
    setStep("#step-one", "done", "Instala\u00e7\u00e3o conclu\u00edda"); setStep("#step-two", "running", "Instalando APK...");
    setLog([["17:42:08", `Build: ${selectedBuild.file}`], ["17:42:31", "MuMu 1: instala\u00e7\u00e3o conclu\u00edda."], ["17:42:32", "Enviando APK para emulator-5556..."]]);
  } else if (state === "success") {
    setBadge("INSTALA\u00c7\u00c3O CONCLU\u00cdDA", "is-online");
    $("#activity-summary").textContent = "2 de 2 instaladas";
    $("#progress-fill").style.width = "100%";
    setStep("#step-one", "done", "Vers\u00e3o 1.0.5 validada"); setStep("#step-two", "done", "Vers\u00e3o 1.0.5 validada");
    setLog([["17:42:31", "MuMu 1: instala\u00e7\u00e3o conclu\u00edda."], ["17:42:55", "MuMu 2: instala\u00e7\u00e3o conclu\u00edda."], ["17:42:57", "Vers\u00e3o e data de atualiza\u00e7\u00e3o validadas nas duas inst\u00e2ncias."]]);
  } else {
    setBadge("FALHA NA INSTALA\u00c7\u00c3O", "is-error");
    $("#activity-summary").textContent = "ADB retornou um erro";
    $("#progress-fill").style.width = "67%";
    setStep("#step-one", "done", "Instala\u00e7\u00e3o conclu\u00edda"); setStep("#step-two", "error", "Falha no ADB");
    setLog([["17:42:31", "MuMu 1: instala\u00e7\u00e3o conclu\u00edda."], ["17:42:44", "ERRO: emulator-5556 n\u00e3o respondeu ao comando install."]]);
  }
}

$("#state-select").addEventListener("change", (event) => setState(event.target.value, false));
$("#scale-range").addEventListener("input", (event) => { document.documentElement.style.setProperty("--window-scale", event.target.value / 100); $("#scale-output").value = `${event.target.value}%`; });
$("#refresh-all").addEventListener("click", () => { const icon = $("#refresh-all .icon"); icon.animate([{ transform: "rotate(0)" }, { transform: "rotate(360deg)" }], { duration: 520 }); sequenceTimers.push(setTimeout(() => { setState("ready"); showToast("Builds e inst\u00e2ncias atualizadas."); }, 450)); });
$("#install-build").addEventListener("click", () => { $("#modal-file").textContent = selectedBuild.file; $("#confirm-modal").hidden = false; });
$$('[data-close-modal]').forEach((element) => element.addEventListener("click", () => { $("#confirm-modal").hidden = true; }));
$("#confirm-install").addEventListener("click", () => { $("#confirm-modal").hidden = true; setState("installing-one"); showToast("Instala\u00e7\u00e3o simulada iniciada."); sequenceTimers.push(setTimeout(() => setState("installing-two", true, true), 1100)); sequenceTimers.push(setTimeout(() => { setState("success", true, true); showToast("Build instalada nas duas inst\u00e2ncias."); }, 2300)); });
$("#reset-lab").addEventListener("click", () => { clearSequence(); $("#scale-range").value = 88; $("#scale-output").value = "88%"; document.documentElement.style.setProperty("--window-scale", .88); selectedBuild = builds[0]; selectBuild("210"); setState("ready"); showToast("Laboratorio restaurado."); });
document.addEventListener("keydown", (event) => { if (event.key === "Escape") $("#confirm-modal").hidden = true; });

selectBuild("210");
setState("ready");
renderIcons();
