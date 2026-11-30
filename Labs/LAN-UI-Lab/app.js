const $ = (selector) => document.querySelector(selector);
const $$ = (selector) => [...document.querySelectorAll(selector)];

const modal = $("#lan-modal");
const trigger = $("#lan-trigger");
const stateSelect = $("#state-select");
const statusDot = $(".status-dot");
const connectionLabel = $("#connection-label");
const startButton = $("#start-fight");
const leaveButton = $("#leave-room");
const createButton = $("#create-room");
const joinButton = $("#join-room");
const message = $("#room-message");
const toast = $("#toast");

const states = {
  outside: {
    label: "FORA DA SALA",
    message: "Selecione uma sala ou crie uma nova.",
    online: false,
    canStart: false,
    canLeave: false,
  },
  "p1-waiting": {
    label: "P1 • AGUARDANDO P2",
    message: "Sala criada. Aguardando o segundo jogador.",
    online: true,
    canStart: false,
    canLeave: true,
  },
  "p1-ready": {
    label: "P1 • CONEXÃO PRONTA",
    message: "Dois jogadores conectados. Você pode iniciar a luta.",
    online: true,
    canStart: true,
    canLeave: true,
  },
  "p2-ready": {
    label: "P2 • CONEXÃO PRONTA",
    message: "Aguardando o criador da sala iniciar a luta.",
    online: true,
    canStart: false,
    canLeave: true,
  },
  starting: {
    label: "ABRINDO ARENA…",
    message: "Pedido confirmado. Sincronizando os dois aparelhos.",
    online: true,
    canStart: false,
    canLeave: false,
  },
};

function setState(name) {
  const state = states[name] ?? states.outside;
  stateSelect.value = name in states ? name : "outside";
  connectionLabel.textContent = state.label;
  message.textContent = state.message;
  statusDot.classList.toggle("is-online", state.online);
  startButton.disabled = !state.canStart;
  leaveButton.disabled = !state.canLeave;
  createButton.disabled = state.online;
  joinButton.disabled = state.online;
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

function selectRoom(row) {
  $$(".room-row").forEach((item) => item.classList.toggle("is-selected", item === row));
  $("#detail-room").textContent = row.dataset.room;
  $("#detail-host").textContent = row.dataset.host;
  $("#detail-ping").textContent = `${row.dataset.ping} ms`;
  $("#detail-players").textContent = row.dataset.players;
  $("#room-code").value = row.dataset.room.toLowerCase().replaceAll(" ", "-");
  message.textContent = row.dataset.players.startsWith("2")
    ? "Esta sala está cheia. Selecione outra sala."
    : `Sala “${row.dataset.room}” selecionada.`;
}

trigger.addEventListener("click", () => toggleModal());
$("#toggle-modal").addEventListener("click", () => toggleModal());
$("#close-modal").addEventListener("click", () => toggleModal(false));

$("#compare-reference").addEventListener("change", (event) => {
  $("#reference-layer").classList.toggle("is-visible", event.target.checked);
});

stateSelect.addEventListener("change", (event) => setState(event.target.value));

$("#scale-range").addEventListener("input", (event) => {
  const value = Number(event.target.value);
  document.documentElement.style.setProperty("--ui-scale", value / 100);
  $("#scale-output").value = `${value}%`;
});

$("#reset-lab").addEventListener("click", () => {
  document.documentElement.style.setProperty("--ui-scale", 1);
  $("#scale-range").value = 100;
  $("#scale-output").value = "100%";
  $("#compare-reference").checked = false;
  $("#reference-layer").classList.remove("is-visible");
  $("#relay-address").value = "192.168.255.103";
  $("#room-code").value = "sf2-lan";
  setState("outside");
  toggleModal(true);
  selectRoom($(".room-row"));
  showToast("Protótipo restaurado.");
});

$$(".room-row").forEach((row) => row.addEventListener("click", () => selectRoom(row)));

$("#refresh-rooms").addEventListener("click", () => {
  message.textContent = "Buscando salas na rede local…";
  setTimeout(() => {
    message.textContent = "3 salas encontradas — simulação do laboratório.";
    showToast("Lista de salas atualizada.");
  }, 600);
});

createButton.addEventListener("click", () => {
  setState("p1-waiting");
  stateSelect.value = "p1-waiting";
  showToast("Sala criada — simulação P1.");
});

joinButton.addEventListener("click", () => {
  const selected = $(".room-row.is-selected");
  if (selected?.dataset.players.startsWith("2")) {
    showToast("A sala selecionada está cheia.");
    return;
  }
  setState("p2-ready");
  stateSelect.value = "p2-ready";
  showToast("Entrada confirmada — simulação P2.");
});

startButton.addEventListener("click", () => {
  setState("starting");
  stateSelect.value = "starting";
  showToast("Abrindo arena nos dois aparelhos…");
});

leaveButton.addEventListener("click", () => {
  setState("outside");
  stateSelect.value = "outside";
  showToast("Você saiu da sala.");
});

setState("outside");
