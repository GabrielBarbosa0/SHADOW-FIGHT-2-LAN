const $ = (selector) => document.querySelector(selector);

const badge = $("#relay-badge");
const badgeText = $("#relay-badge-text");
const summary = $("#relay-summary");
const playersCount = $("#players-count");
const startButton = $("#start-relay");
const stopButton = $("#stop-relay");
const roomCode = $("#room-code");
const relayPort = $("#relay-port");
const relayAddress = $("#relay-address");
const equipmentMode = $("#equipment-mode");
const rerollEquipment = $("#reroll-equipment");
const activityLog = $("#activity-log");
const toast = $("#toast");
const playerCards = [$("#player-one"), $("#player-two")];
let lastState = null;
let requestInFlight = false;

function showToast(message) {
  toast.textContent = message;
  toast.classList.add("is-visible");
  clearTimeout(showToast.timer);
  showToast.timer = setTimeout(() => toast.classList.remove("is-visible"), 1800);
}

async function request(path, options = {}) {
  const response = await fetch(path, {
    cache: "no-store",
    headers: { "Content-Type": "application/json", ...(options.headers || {}) },
    ...options,
  });
  const body = await response.json().catch(() => ({}));
  if (!response.ok) throw new Error(body.error || `Falha HTTP ${response.status}`);
  return body;
}

function setPlayer(card, player) {
  const connected = Boolean(player?.connected);
  card.classList.toggle("is-connected", connected);
  card.querySelector(".player-status").textContent = connected ? "CONECTADO" : "Aguardando jogador";
  card.querySelector(".device").textContent = connected ? player.device : "—";
  card.querySelector(".address").textContent = connected ? player.address : "—";
  card.querySelector(".activity").textContent = connected ? player.activity : "—";
  const loadout = player.loadout;
  const loadoutSummary = card.querySelector(".loadout-summary span");
  loadoutSummary.textContent = [
    loadout.weaponLabel, loadout.armorLabel, loadout.helmLabel, loadout.magicLabel,
  ].join(" • ");
  loadoutSummary.title = loadoutSummary.textContent;
  card.querySelector(".connection-state use").setAttribute(
    "href", connected ? "#icon-check" : "#icon-waiting",
  );
}

function renderLogs(logs) {
  const shouldStick = activityLog.scrollHeight - activityLog.scrollTop - activityLog.clientHeight < 24;
  activityLog.replaceChildren(...logs.map((entry) => {
    const line = document.createElement("p");
    const time = document.createElement("time");
    const text = document.createElement("span");
    time.textContent = entry.time;
    text.textContent = entry.message;
    line.append(time, text);
    return line;
  }));
  if (shouldStick) activityLog.scrollTop = activityLog.scrollHeight;
}

function render(state) {
  lastState = state;
  badge.className = `relay-badge ${state.badgeClass}`;
  badgeText.textContent = state.badge;
  summary.textContent = state.summary;
  playersCount.textContent = `${state.playerCount} DE 2 CONECTADOS`;
  relayAddress.value = state.addresses.join(" • ") || "IP não encontrado";
  if (document.activeElement !== roomCode) roomCode.value = state.roomCode;
  if (document.activeElement !== relayPort) relayPort.value = String(state.port);
  startButton.disabled = state.locked || requestInFlight;
  stopButton.disabled = !state.running || requestInFlight;
  roomCode.disabled = state.locked;
  relayPort.disabled = state.locked;
  equipmentMode.disabled = state.equipmentLocked || requestInFlight;
  equipmentMode.classList.toggle("is-random", state.equipmentRandom);
  equipmentMode.classList.toggle("is-expanded", state.equipmentExpanded);
  equipmentMode.querySelector("span").textContent = state.equipmentExpanded
    ? "EQUIPAMENTO EXPANDIDO"
    : state.equipmentRandom ? "EQUIPAMENTO ALEATÓRIO" : "EQUIPAMENTO PADRÃO";
  rerollEquipment.disabled = !state.equipmentRandom || state.equipmentLocked || requestInFlight;
  playerCards.forEach((card, index) => setPlayer(card, state.players[index]));
  renderLogs(state.logs);
}

async function refresh() {
  try {
    render(await request("/api/state"));
  } catch (error) {
    badge.className = "relay-badge is-error";
    badgeText.textContent = "SERVIDOR INDISPONÍVEL";
    summary.textContent = error.message;
  }
}

roomCode.addEventListener("input", () => {
  roomCode.value = roomCode.value.toUpperCase().replace(/[^A-Z0-9]/g, "").slice(0, 4);
});
relayPort.addEventListener("input", () => {
  relayPort.value = relayPort.value.replace(/\D/g, "").slice(0, 5);
});

startButton.addEventListener("click", async () => {
  const token = roomCode.value.trim();
  const port = Number(relayPort.value);
  if (!/^[A-Z0-9]{4}$/.test(token)) return showToast("Use quatro letras ou números");
  if (!Number.isInteger(port) || port < 1 || port > 65535) return showToast("Porta UDP inválida");
  requestInFlight = true;
  if (lastState) render(lastState);
  try {
    render(await request("/api/start", {
      method: "POST", body: JSON.stringify({ token, port }),
    }));
    showToast("Relay iniciado");
  } catch (error) {
    showToast(error.message);
  } finally {
    requestInFlight = false;
    await refresh();
  }
});

stopButton.addEventListener("click", async () => {
  requestInFlight = true;
  if (lastState) render(lastState);
  try {
    render(await request("/api/stop", { method: "POST", body: "{}" }));
    showToast("Relay encerrando");
  } catch (error) {
    showToast(error.message);
  } finally {
    requestInFlight = false;
    await refresh();
  }
});

equipmentMode.addEventListener("click", async () => {
  const modes = ["standard", "random", "expanded"];
  const current = modes.indexOf(lastState?.equipmentMode || "expanded");
  const mode = modes[(current + 1) % modes.length];
  requestInFlight = true;
  if (lastState) render(lastState);
  try {
    render(await request("/api/equipment/mode", {
      method: "POST", body: JSON.stringify({ mode }),
    }));
    const messages = {
      standard: "Equipamento padrão ativado",
      random: "Equipamento aleatório validado ativado",
      expanded: "Equipamento expandido experimental ativado",
    };
    showToast(messages[mode]);
  } catch (error) {
    showToast(error.message);
  } finally {
    requestInFlight = false;
    await refresh();
  }
});

rerollEquipment.addEventListener("click", async () => {
  requestInFlight = true;
  if (lastState) render(lastState);
  try {
    render(await request("/api/equipment/reroll", { method: "POST", body: "{}" }));
    showToast("Novos equipamentos sorteados");
  } catch (error) {
    showToast(error.message);
  } finally {
    requestInFlight = false;
    await refresh();
  }
});

$("#copy-ip").addEventListener("click", async () => {
  const value = relayAddress.value.split(" • ", 1)[0];
  try {
    await navigator.clipboard.writeText(value);
    showToast("IP copiado");
  } catch (_) {
    relayAddress.select();
    showToast("Selecione e copie o IP");
  }
});

$("#clear-log").addEventListener("click", async () => {
  try {
    render(await request("/api/logs/clear", { method: "POST", body: "{}" }));
    showToast("Atividade limpa");
  } catch (error) {
    showToast(error.message);
  }
});

refresh();
setInterval(refresh, 500);
