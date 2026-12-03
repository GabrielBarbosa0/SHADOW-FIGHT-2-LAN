const $ = (selector) => document.querySelector(selector);
const $$ = (selector) => [...document.querySelectorAll(selector)];
let timers = [];
let toastTimer;
function icons(root = document) { lucide.createIcons({ root }); }
function clearTimers() { timers.forEach(clearTimeout); timers = []; }
function stamp() { return new Date().toLocaleTimeString("pt-BR", { hour12: false }); }
function outputName() { return `Shadow-Fight-2-Definitive-Edition-LAN-prototype-${$("#prototype-input").value || 218}.apk`; }
function refreshOutput() { $("#output-file").textContent = outputName(); $("#modal-file").textContent = outputName(); }
function toast(message) { const node = $("#toast"); node.textContent = message; node.classList.add("is-visible"); clearTimeout(toastTimer); toastTimer = setTimeout(() => node.classList.remove("is-visible"), 2200); }
function badge(text, className) { $("#app-status").className = `status-pill ${className}`; $("#app-status-text").textContent = text; }
function log(lines) { const node = $("#activity-log"); node.replaceChildren(); lines.forEach((message) => { const row = document.createElement("p"); const time = document.createElement("time"); const text = document.createElement("span"); time.textContent = stamp(); text.textContent = message; row.append(time, text); node.append(row); }); }
function warnBase(active) { const row = $('[data-check="base"]'); row.classList.toggle("is-warning", active); const old = row.querySelector("svg, i.icon"); const icon = document.createElement("i"); icon.className = "icon"; icon.dataset.lucide = active ? "circle-alert" : "circle-check"; old.replaceWith(icon); row.querySelector("strong").textContent = active ? "Combinação incompatível" : "APK-base reconhecido"; row.querySelector("small").textContent = active ? "A bridge exige uma base com DEX validado." : "SHA-256 corresponde ao catálogo."; icons(row); }
function setState(state, syncControl = true, keepTimers = false) {
  if (!keepTimers) clearTimers();
  if (syncControl) $("#state-select").value = state;
  const busy = state === "building";
  $("#build-button").disabled = busy || state === "warning" || state === "error";
  $("#validate-button").disabled = busy;
  warnBase(state === "warning");
  if (state === "ready") { badge("PRONTO PARA VALIDAR", "is-online"); $("#activity-summary").textContent = "Aguardando validação"; $("#progress-fill").style.width = "0%"; log(["Configuração carregada. Nenhum arquivo foi alterado."]); }
  else if (state === "warning") { badge("AÇÃO NECESSÁRIA", "is-error"); $("#activity-summary").textContent = "Base incompatível com o perfil"; $("#progress-fill").style.width = "0%"; log(["BLOQUEADO: a base não permite reconstruir a bridge com segurança.", "Escolha uma base verificada ou o modo somente ARM64."]); }
  else if (state === "building") { badge("GERANDO BUILD", "is-busy"); $("#activity-summary").textContent = "Compilando e assinando"; $("#progress-fill").style.width = "58%"; log(["Pré-validação concluída.", "Compilando bridge Android e hook ARM64...", "Criando nova cópia do APK-base..."]); }
  else if (state === "success") { badge("BUILD CONCLUÍDA", "is-online"); $("#activity-summary").textContent = "Assinatura verificada"; $("#progress-fill").style.width = "100%"; log([`APK criado: ${outputName()}`, "zipalign e assinatura verificados.", "SHA-256 registrado. A build não foi instalada."]); }
  else { badge("FALHA NA BUILD", "is-error"); $("#activity-summary").textContent = "Intermediários preservados"; $("#progress-fill").style.width = "42%"; log(["ERRO: a compilação foi interrompida.", "Nenhum APK existente foi alterado."]); }
}
function validate() { const incompatible = $("#base-select").value === "217" && $("#bridge-toggle").checked && $("#mode-select").value !== "native"; if (incompatible) { setState("warning"); toast("Combinação bloqueada pela pré-validação."); return; } setState("ready"); badge("AMBIENTE VALIDADO", "is-online"); $("#activity-summary").textContent = "Pronto para gerar"; log(["APK-base, dependências, saída e perfil validados."]); toast("Ambiente validado."); }
$("#prototype-input").addEventListener("input", refreshOutput);
$("#mode-select").addEventListener("change", (event) => { $("#bridge-toggle").checked = event.target.value !== "native"; $("#native-toggle").checked = true; setState("ready"); });
$("#base-select").addEventListener("change", () => setState("ready"));
$("#validate-button").addEventListener("click", validate);
$("#build-button").addEventListener("click", () => { refreshOutput(); $("#confirm-modal").hidden = false; });
$("#confirm-build").addEventListener("click", () => { $("#confirm-modal").hidden = true; setState("building"); toast("Geração simulada iniciada."); timers.push(setTimeout(() => { setState("success", true, true); toast("Build simulada concluída."); }, 2100)); });
$("#open-folder-button").addEventListener("click", () => toast("No app funcional, a pasta dist será aberta."));
$$('[data-close-modal]').forEach((node) => node.addEventListener("click", () => { $("#confirm-modal").hidden = true; }));
$("#state-select").addEventListener("change", (event) => setState(event.target.value, false));
$("#scale-range").addEventListener("input", (event) => { document.documentElement.style.setProperty("--window-scale", event.target.value / 100); $("#scale-output").value = `${event.target.value}%`; });
$("#reset-lab").addEventListener("click", () => { clearTimers(); $("#base-select").value = "217"; $("#mode-select").value = "complete"; $("#prototype-input").value = "218"; $$(".option-row input").forEach((input) => { input.checked = true; }); $("#scale-range").value = 88; $("#scale-output").value = "88%"; document.documentElement.style.setProperty("--window-scale", .88); refreshOutput(); setState("ready"); toast("Laboratório restaurado."); });
document.addEventListener("keydown", (event) => { if (event.key === "Escape") $("#confirm-modal").hidden = true; });
$$('[data-lucide="package-cog"]').forEach((node) => { node.dataset.lucide = "package-check"; });
refreshOutput(); setState("ready"); icons();
