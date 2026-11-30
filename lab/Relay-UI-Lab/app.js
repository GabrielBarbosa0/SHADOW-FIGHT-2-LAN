const $ = (selector) => document.querySelector(selector);

const relayWindow = $("#relay-window");
const stateSelect = $("#state-select");
const scaleRange = $("#scale-range");
const scaleOutput = $("#scale-output");
const badge = $("#relay-badge");
const badgeText = $("#relay-badge-text");
const summary = $("#relay-summary");
const playersCount = $("#players-count");
const startButton = $("#start-relay");
const stopButton = $("#stop-relay");
const roomCode = $("#room-code");
const relayPort = $("#relay-port");
const activityLog = $("#activity-log");
const toast = $("#toast");
const playerOne = $("#player-one");
const playerTwo = $("#player-two");

const states = {
  stopped: { badge: "RELAY PARADO", badgeClass: "is-offline", summary: "Configure a sala e inicie o relay.", p1: false, p2: false, locked: false, count: "0 DE 2 CONECTADOS", log: "Relay pronto para iniciar." },
  waiting: { badge: "RELAY ATIVO", badgeClass: "is-online", summary: "Aguardando P1 e P2 na porta UDP 24190.", p1: false, p2: false, locked: true, count: "0 DE 2 CONECTADOS", log: "Relay iniciado em UDP 24190 — aguardando P1 e P2." },
  p1: { badge: "RELAY ATIVO", badgeClass: "is-online", summary: "P1 é o host. Aguardando o segundo jogador.", p1: true, p2: false, locked: true, count: "1 DE 2 CONECTADOS", log: "P1 conectado — player=1 listener=24190." },
  ready: { badge: "SALA PRONTA", badgeClass: "is-online", summary: "Os dois aparelhos estão conectados e prontos.", p1: true, p2: true, locked: true, count: "2 DE 2 CONECTADOS", log: "P2 conectado — configuração da partida confirmada." },
  fighting: { badge: "LUTA ATIVA", badgeClass: "is-online", summary: "Tráfego da luta sendo retransmitido entre P1 e P2.", p1: true, p2: true, locked: true, count: "2 DE 2 CONECTADOS", log: "Luta iniciada — sincronização ativa nos dois aparelhos." },
  error: { badge: "ERRO NO RELAY", badgeClass: "is-error", summary: "A porta UDP 24190 já está em uso.", p1: false, p2: false, locked: false, count: "0 DE 2 CONECTADOS", log: "ERRO: não foi possível abrir a porta UDP 24190." }
};

function now() {
  return new Date().toLocaleTimeString("pt-BR", { hour12: false });
}

function appendLog(message, reset = false) {
  if (reset) activityLog.innerHTML = "";
  const line = document.createElement("p");
  const time = document.createElement("time");
  const text = document.createElement("span");
  time.textContent = now();
  text.textContent = message;
  line.append(time, text);
  activityLog.append(line);
  activityLog.scrollTop = activityLog.scrollHeight;
}

function setPlayer(card, connected, role) {
  card.classList.toggle("is-connected", connected);
  card.querySelector(".player-status").textContent = connected ? "CONECTADO" : "Aguardando jogador";
  card.querySelector(".device").textContent = connected ? (role === 1 ? "POCO X7 PRO" : "MUMU PLAYER") : "—";
  card.querySelector(".address").textContent = connected ? (role === 1 ? "192.168.1.42:53184" : "192.168.1.81:49820") : "—";
  card.querySelector(".activity").textContent = connected ? "sinal agora" : "—";
  const icon = card.querySelector(".connection-state .icon");
  icon.classList.toggle("icon-waiting", !connected);
  icon.classList.toggle("icon-check", connected);
}

function applyState(name, addLog = true) {
  const state = states[name] || states.stopped;
  badge.className = `relay-badge ${state.badgeClass}`;
  badgeText.textContent = state.badge;
  summary.textContent = state.summary;
  playersCount.textContent = state.count;
  setPlayer(playerOne, state.p1, 1);
  setPlayer(playerTwo, state.p2, 2);
  startButton.disabled = state.locked;
  stopButton.disabled = !state.locked;
  roomCode.disabled = state.locked;
  relayPort.disabled = state.locked;
  if (addLog) appendLog(state.log, true);
}

function showToast(message) {
  toast.textContent = message;
  toast.classList.add("is-visible");
  clearTimeout(showToast.timer);
  showToast.timer = setTimeout(() => toast.classList.remove("is-visible"), 1700);
}

roomCode.addEventListener("input", () => {
  roomCode.value = roomCode.value.toUpperCase().replace(/[^A-Z0-9]/g, "").slice(0, 4);
});
relayPort.addEventListener("input", () => {
  relayPort.value = relayPort.value.replace(/\D/g, "").slice(0, 5);
});
stateSelect.addEventListener("change", () => applyState(stateSelect.value));
scaleRange.addEventListener("input", () => {
  const scale = Number(scaleRange.value);
  relayWindow.style.setProperty("--window-scale", String(scale / 100));
  scaleOutput.value = `${scale}%`;
});
startButton.addEventListener("click", () => {
  stateSelect.value = "waiting";
  applyState("waiting");
  showToast("Relay iniciado no laboratório");
});
stopButton.addEventListener("click", () => {
  stateSelect.value = "stopped";
  applyState("stopped");
  showToast("Relay encerrado no laboratório");
});
$("#copy-ip").addEventListener("click", async () => {
  const value = $("#relay-address").value;
  try { await navigator.clipboard.writeText(value); } catch (_) { /* file:// pode negar clipboard */ }
  appendLog(`IP ${value} copiado.`);
  showToast("IP copiado");
});
$("#clear-log").addEventListener("click", () => {
  activityLog.innerHTML = "";
  showToast("Atividade limpa");
});
$("#reset-lab").addEventListener("click", () => {
  stateSelect.value = "stopped";
  scaleRange.value = "90";
  scaleOutput.value = "90%";
  relayWindow.style.setProperty("--window-scale", ".9");
  roomCode.value = "SF2L";
  relayPort.value = "24190";
  applyState("stopped");
  showToast("Laboratório restaurado");
});

applyState("stopped", false);
