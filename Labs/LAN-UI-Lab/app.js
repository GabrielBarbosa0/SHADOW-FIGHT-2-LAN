const $ = (selector) => document.querySelector(selector);

const modal = $("#lan-modal");
const trigger = $("#lan-trigger");
const stateSelect = $("#state-select");
const statusDot = $(".status-dot");
const connectionLabel = $("#connection-label");
const roomStatus = $("#room-status");
const startButton = $("#start-fight");
const leaveButton = $("#leave-room");
const createButton = $("#create-room");
const joinButton = $("#join-room");
const playerOne = $("#player-one");
const playerTwo = $("#player-two");
const toast = $("#toast");
const gameFrame = $("#game-frame");

const states = {
  outside: { label: "FORA DA SALA", message: "Configure o relay e escolha uma ação.", online: false, p1: false, p2: false, canStart: false, canLeave: false },
  "p1-waiting": { label: "SALA CRIADA", message: "P1 conectado. Aguardando o segundo jogador.", online: true, p1: true, p2: false, canStart: false, canLeave: true },
  "p1-ready": { label: "CONEXÃO PRONTA", message: "P1 é o host e pode iniciar a luta.", online: true, p1: true, p2: true, canStart: true, canLeave: true },
  "p2-ready": { label: "CONEXÃO PRONTA", message: "P2 conectado. Aguardando o host iniciar.", online: true, p1: true, p2: true, canStart: false, canLeave: true },
  starting: { label: "INICIANDO LUTA", message: "Sincronizando os dois jogadores…", online: true, p1: true, p2: true, canStart: false, canLeave: false },
};

function refreshIcons() {
  if (window.lucide) window.lucide.createIcons({ attrs: { "stroke-width": 2 } });
}

function setPlayer(card, connected) {
  card.classList.toggle("is-connected", connected);
  card.querySelector(".player-status").textContent = connected ? "Conectado" : "Offline";
  card.querySelector(".state-icon").setAttribute("data-lucide", connected ? "circle-check" : "circle-dashed");
}

function setState(name) {
  const validName = name in states ? name : "outside";
  const state = states[validName];
  stateSelect.value = validName;
  connectionLabel.textContent = state.label;
  roomStatus.textContent = state.message;
  statusDot.classList.toggle("is-online", state.online);
  startButton.disabled = !state.canStart;
  leaveButton.disabled = !state.canLeave;
  createButton.disabled = state.online;
  joinButton.disabled = state.online;
  setPlayer(playerOne, state.p1);
  setPlayer(playerTwo, state.p2);
  gameFrame.classList.toggle("is-duel", validName === "starting");
  refreshIcons();
}

function toggleModal(force) {
  const shouldOpen = typeof force === "boolean" ? force : !modal.classList.contains("is-open");
  modal.classList.toggle("is-open", shouldOpen);
  trigger.setAttribute("aria-expanded", String(shouldOpen));
}

let toastTimer;
function showToast(text) {
  toast.textContent = text;
  toast.classList.add("is-visible");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => toast.classList.remove("is-visible"), 2200);
}

trigger.addEventListener("click", () => toggleModal());
$("#toggle-modal").addEventListener("click", () => toggleModal());
$("#close-modal").addEventListener("click", () => toggleModal(false));
stateSelect.addEventListener("change", (event) => setState(event.target.value));

$("#scale-range").addEventListener("input", (event) => {
  const value = Number(event.target.value);
  document.documentElement.style.setProperty("--ui-scale", value / 100);
  $("#scale-output").value = `${value}%`;
});

createButton.addEventListener("click", () => { setState("p1-waiting"); showToast("Sala criada — simulação P1."); });
joinButton.addEventListener("click", () => { setState("p2-ready"); showToast("Entrada confirmada — simulação P2."); });
startButton.addEventListener("click", () => { setState("starting"); showToast("Abrindo arena nos dois aparelhos…"); });
leaveButton.addEventListener("click", () => { setState("outside"); showToast("Você saiu da sala."); });

$("#reset-lab").addEventListener("click", () => {
  document.documentElement.style.setProperty("--ui-scale", 1);
  $("#scale-range").value = 100;
  $("#scale-output").value = "100%";
  $("#relay-address").value = "192.168.255.103";
  $("#room-code").value = "sf2-lan";
  $("#relay-port").value = "24190";
  setState("outside");
  toggleModal(true);
  showToast("Laboratório restaurado.");
});

const requestedState = new URLSearchParams(window.location.search).get("state");
setState(requestedState in states ? requestedState : "outside");
refreshIcons();
