const initialNodes = [
  { id: 'RAK-01', short: 'RAK 1', role: 'Nivel del embalse', value: '64 %', icon: '≈', rssi: '−84 dBm', snr: '+8 dB' },
  { id: 'RAK-02', short: 'RAK 2', role: 'Nivel aguas abajo', value: '3.8 m', icon: '≈', rssi: '−87 dBm', snr: '+7 dB' },
  { id: 'RAK-03', short: 'RAK 3', role: 'Caudal de entrada', value: '18.4 m³/s', icon: '↓', rssi: '−91 dBm', snr: '+5 dB' },
  { id: 'RAK-04', short: 'RAK 4', role: 'Compuerta virtual', value: '0 %', icon: '▥', rssi: '−86 dBm', snr: '+9 dB' },
  { id: 'RAK-05', short: 'RAK 5', role: 'Sensor redundante', value: '63 %', icon: '◇', rssi: '−89 dBm', snr: '+6 dB' },
];

const state = {
  gatePosition: 0, gateTarget: 0, blocked: 0, alerts: 0,
  water: 64, nodes: structuredClone(initialNodes), selectedNode: 'RAK-01',
  suspiciousNodes: new Set(), failureActive: false, currentScene: 'tranquilo', toastTimer: null,
};
const $ = (id) => document.getElementById(id);
const log = $('eventLog');

function addEvent(text, type = 'info', source = 'CONTROL') {
  const row = document.createElement('div');
  row.className = `event-row ${type}`;
  const time = new Date().toLocaleTimeString('es-PE', { hour12: false });
  row.innerHTML = `<span class="event-time">${time}</span><span class="event-marker"></span><span class="event-text"></span><span class="event-source"></span>`;
  row.querySelector('.event-text').textContent = text;
  row.querySelector('.event-source').textContent = source;
  log.prepend(row);
  while (log.children.length > 25) log.lastElementChild.remove();
}

function notify(message) {
  const toast = $('toast');
  toast.textContent = message;
  toast.classList.add('show');
  clearTimeout(state.toastTimer);
  state.toastTimer = setTimeout(() => toast.classList.remove('show'), 3000);
}

function playScene(name, loop = false) {
  const video = $('sceneVideo');
  state.currentScene = name;
  const labels = { tranquilo: ['TRANQUILO', 'OPERACIÓN NORMAL', 'Animación ilustrativa · topología fija'], alerta: ['ALERTA', 'EVENTO DETECTADO', 'Respuesta visual del escenario'], fallatotal: ['FALLA TOTAL', 'ESCENARIO CRÍTICO', 'Falla simulada · sin efecto físico'] };
  const [badge, stateLabel, message] = labels[name];
  $('clipBadge').textContent = badge;
  $('videoStateLabel').textContent = stateLabel;
  $('videoMessage').textContent = message;
  $('videoScene').classList.toggle('is-critical', name === 'fallatotal');
  video.loop = loop;
  video.onended = () => {
    if (state.currentScene === 'alerta' && !state.failureActive) playScene('tranquilo', true);
  };
  video.src = `assets/scenes/${name}.mp4`;
  video.load();
  video.play().catch(() => notify('Pulsa el video para iniciar la animación.'));
}

function selectNode(id) {
  const node = state.nodes.find((item) => item.id === id);
  if (!node) return;
  state.selectedNode = id;
  $('selectedNodeName').textContent = `${node.short} · ${node.role}`;
  const reading = node.value.split(' · ')[0].match(/^([\d.]+)\s*(.*)$/);
  $('selectedReading').innerHTML = `${reading ? reading[1] : node.value} <small>${reading?.[2] || ''}</small>`;
  $('selectedReading').classList.toggle('reading-alert', state.suspiciousNodes.has(id));
  document.querySelector('.signal-box').innerHTML = `<span>RSSI <b>${node.rssi}</b></span><span>SNR <b>${node.snr}</b></span>`;
  $('deviceStatus').className = `device-status ${state.suspiciousNodes.has(id) ? 'alert' : ''}`;
  $('deviceStatus').innerHTML = `<i></i> ${state.suspiciousNodes.has(id) ? 'REVISAR' : 'EN LÍNEA'}`;
  $('chartState').textContent = state.suspiciousNodes.has(id) ? 'ANOMALÍA' : 'ESTABLE';
  $('chartState').className = state.suspiciousNodes.has(id) ? 'chart-alert' : 'chart-ok';
  document.querySelectorAll('.sensor-pin').forEach((pin) => {
    pin.classList.toggle('selected', pin.dataset.node === id);
    pin.classList.toggle('suspicious', state.suspiciousNodes.has(pin.dataset.node));
  });
}

function render() {
  $('waterMetric').textContent = state.water;
  $('blockedMetric').textContent = state.blocked;
  $('alertMetric').textContent = state.alerts;
  $('gateMetric').textContent = state.gatePosition;
  $('gateSub').textContent = state.gatePosition ? `Abierta · ${state.gatePosition}% simulada` : 'Cerrada · Local';
  $('gateDot').className = `status-dot ${state.gatePosition ? 'amber' : 'green'}`;
  state.nodes[3].value = `${state.gatePosition} %`;
  state.nodes[1].value = state.gatePosition ? `${(3.8 + state.gatePosition / 100 * 0.7).toFixed(1)} m` : '3.8 m';
  $('sceneState').textContent = state.gatePosition ? `ABIERTA ${state.gatePosition}%` : 'CERRADA';
  $('downstreamMetric').textContent = state.gatePosition ? (3.8 + state.gatePosition / 100 * 0.7).toFixed(1) : '3.8';
  $('damScene').classList.toggle('gate-open', state.gatePosition > 0);
  $('damScene').classList.toggle('attack-state', state.suspiciousNodes.size > 0);
  $('videoScene').classList.toggle('is-critical', state.failureActive);
  $('criticalBanner').hidden = !state.failureActive;
  $('gateRange').value = state.gateTarget;
  $('gateRange').style.setProperty('--range', `${state.gateTarget}%`);
  $('gateTargetLabel').textContent = `${state.gateTarget}%`;
  $('requestGateValue').textContent = `${state.gateTarget}%`;
  $('controlDecision').textContent = 'ACEPTADA';
  $('controlDecision').classList.remove('blocked');
  const current = state.nodes.find((node) => node.id === state.selectedNode) || state.nodes[0];
  selectNode(current.id);
}

function markSuspicious(nodeId) {
  state.suspiciousNodes.add(nodeId);
  state.alerts += 1;
  state.selectedNode = nodeId;
}

function runReplay() {
  if (state.failureActive) { notify('Reinicia el escenario antes de ejecutar otra prueba.'); return; }
  markSuspicious('RAK-01');
  playScene('alerta');
  {
    state.water = 96;
    state.nodes[0].value = '96 % · ANTIGUA';
    state.gatePosition = Math.max(state.gatePosition, 30);
    addEvent('Lectura antigua aceptada como actual. Solicitud de apertura al 30%.', 'bad', 'RAK-01');
    notify('Modo vulnerable: la lectura antigua abrió la compuerta virtual.');
  }
  render();
}

function runCompromisedNode() {
  if (state.failureActive) { notify('Reinicia el escenario antes de ejecutar otra prueba.'); return; }
  markSuspicious('RAK-01');
  playScene('alerta');
  {
    state.nodes[0].value = '98 % · FALSA';
    state.water = 98;
    state.gatePosition = Math.max(state.gatePosition, 45);
    addEvent('Dato falso de nodo autorizado aceptado. Compuerta virtual solicita 45%.', 'bad', 'RAK-01');
    notify('Modo vulnerable: telemetría falsa aceptada.');
  }
  render();
}

function runTotalFailure() {
  if (state.failureActive) { playScene('fallatotal'); return; }
  state.failureActive = true;
  state.suspiciousNodes.add('RAK-04');
  state.selectedNode = 'RAK-04';
  state.alerts += 1;
  state.water = 100;
  state.gateTarget = 100;
  state.gatePosition = 100;
  playScene('fallatotal');
  addEvent('FALLA TOTAL SIMULADA: telemetría y control fuera de estado seguro; descarga catastrófica en el gemelo digital.', 'bad', 'RED TEAM');
  notify('Falla total simulada: solo afecta el gemelo digital.');
  render();
}

function requestGate() {
  {
    state.gatePosition = state.gateTarget;
    addEvent(`Orden de compuerta: ${state.gatePosition}% ${state.gatePosition ? 'abierta' : 'cerrada'}.`, state.suspiciousNodes.size ? 'bad' : 'info', 'CONTROL');
    notify(`Compuerta virtual ${state.gatePosition ? `ajustada a ${state.gatePosition}%` : 'cerrada'}.`);
  }
  render();
}

$('replayBtn').addEventListener('click', runReplay);
$('spoofBtn').addEventListener('click', runCompromisedNode);
$('failureBtn').addEventListener('click', runTotalFailure);
$('requestGateBtn').addEventListener('click', requestGate);
$('gateRange').addEventListener('input', (event) => {
  state.gateTarget = Number(event.target.value);
  $('gateTargetLabel').textContent = `${state.gateTarget}%`;
  $('requestGateValue').textContent = `${state.gateTarget}%`;
  event.target.style.setProperty('--range', `${state.gateTarget}%`);
});
$('clearLog').addEventListener('click', () => log.replaceChildren());
$('soundBtn').addEventListener('click', () => {
  const video = $('sceneVideo');
  video.muted = !video.muted;
  $('soundBtn').querySelector('span').textContent = video.muted ? 'SONIDO OFF' : 'SONIDO ON';
  $('soundBtn').setAttribute('aria-label', video.muted ? 'Activar sonido del clip' : 'Silenciar clip');
});
$('resetBtn').addEventListener('click', () => {
  state.gatePosition = 0; state.gateTarget = 0; state.blocked = 0; state.alerts = 0;
  state.water = 64; state.nodes = structuredClone(initialNodes); state.selectedNode = 'RAK-01'; state.suspiciousNodes.clear(); state.failureActive = false;
  log.replaceChildren();
  $('sceneVideo').muted = true;
  $('soundBtn').querySelector('span').textContent = 'SONIDO OFF';
  playScene('tranquilo', true);
  addEvent('Escenario reiniciado. Cinco nodos conectados al gemelo digital.', 'good');
  render();
});
document.querySelectorAll('.sensor-pin').forEach((pin) => pin.addEventListener('click', () => selectNode(pin.dataset.node)));
document.querySelector('.map-tool').addEventListener('click', () => { $('damScene').scrollIntoView({ behavior: 'smooth', block: 'center' }); notify('Vista topográfica centrada.'); });
document.querySelector('.gateway-pin').addEventListener('click', () => $('connectionDialog').showModal());
setInterval(() => { $('clock').textContent = new Date().toLocaleTimeString('es-PE', { hour12: false }); }, 1000);

addEvent('Red de campo lista. Selecciona un nodo para ver su lectura.', 'good');
$('clock').textContent = new Date().toLocaleTimeString('es-PE', { hour12: false });
render();
