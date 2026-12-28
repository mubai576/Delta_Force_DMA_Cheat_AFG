// 界面控制与数据轮询模块：
//   boot() -> loadCfg()/loadActiveMap()/resize()/poll()
//   poll() -> updateUI() -> updateSmoothTargets()/renderHighLoot()/renderTeams()/draw()
//   用户交互（拖拽/缩放/提示框/面板/配置） -> saveCfg()/applyUiState() 并触发重绘。
import { MAPS, DEFAULTS, resolveMap } from './constants.js';
import { $, canvas, c, cfgKey, ids } from './dom.js';
import { app } from './state.js';
import {
  setAssetsChanged,
  loadAssets,
  lootQuality,
  formatPrice,
  lootTotalPrice,
  lootName,
  heroName,
  levelColor,
  weaponColor,
  weaponName,
  equipmentText
} from './assets.js';
import {
  clamp,
  rawPoints,
  countRelations,
  visiblePoints,
  nearestRegion,
  color,
  htmlEscape,
  worldToUV,
  localPoint,
  markerRadius,
  healthColor
} from './logic.js';
import { draw, loadActiveMap, updateSmoothTargets, resize } from './render.js';
import { renderHighLoot, renderTeams } from './panels.js';

const teamsPanel = $('teamsPanel');
const teamsBtn = $('teamsBtn');
const settingsPanel = $('settingsPanel');
const settingsBtn = $('settingsBtn');

function normalizeRoomId(raw) {
  // 房间号会进入 URL 与请求参数，只接受固定字符集和长度，非法值回退 default。
  const text = String(raw ?? '').trim();
  if (!text) return 'default';
  return /^[A-Za-z0-9_-]{1,32}$/.test(text) ? text : 'default';
}

function normalizeAccessToken(raw) {
  // 令牌只接受与服务端一致的 ASCII 字符集合；新链接可放在 fragment 中避免随请求发送。
  const text = String(raw ?? '').trim();
  return /^[A-Za-z0-9_-]{1,64}$/.test(text) ? text : '';
}

const queryParams = new URLSearchParams(location.search);
const hashParams = new URLSearchParams(location.hash.slice(1));
export const ROOM_ID = normalizeRoomId(queryParams.get('room'));
export const ACCESS_TOKEN = normalizeAccessToken(hashParams.get('token') || queryParams.get('token'));

// 兼容旧链接。替换当前历史记录，避免刷新时再次把令牌发到服务器的请求 URL。
if (queryParams.has('token')) {
  queryParams.delete('token');
  if (ACCESS_TOKEN) hashParams.set('token', ACCESS_TOKEN);
  try {
    const url = new URL(location.href);
    url.search = queryParams.toString();
    url.hash = hashParams.toString();
    history.replaceState(history.state, '', url);
  } catch {
    // 受限的浏览器环境可能禁用 History API，仍可使用本次读取的令牌。
  }
}

export function applyUiState() {
  const toggleHidden = (id, show) => {
    const el = $(id);
    if (el) el.classList.toggle('hidden', !show);
  };

  toggleHidden('osdStatus', c.osdShowStatus.checked);
  toggleHidden('osdHighLoot', c.osdShowHighLoot.checked);
  toggleHidden('osdTelemetry', c.osdShowTelemetry.checked);
  toggleHidden('osdLegend', c.osdShowLegend.checked);
  toggleHidden('osdDiag', c.osdShowDiag.checked);
  document.body.classList.toggle('diag-open', c.osdShowDiag.checked);

  const osdOpacity = clamp(Number(c.osdOpacity.value) || 0.85, 0.3, 1);
  document.documentElement.style.setProperty('--osd-opacity', osdOpacity.toFixed(2));
  const osdOpacityVal = $('osdOpacityVal');
  if (osdOpacityVal) osdOpacityVal.textContent = Math.round(osdOpacity * 100) + '%';

  const markerSizeVal = $('markerSizeVal');
  if (markerSizeVal) markerSizeVal.textContent = `${markerRadius()}px`;

  toggleHidden('pausedBanner', app.isPaused);
  const pauseBtn = $('pauseBtn');
  if (pauseBtn) {
    pauseBtn.classList.toggle('active', app.isPaused);
    pauseBtn.setAttribute('aria-pressed', String(app.isPaused));
  }
  const pauseBtnText = $('pauseBtnText');
  if (pauseBtnText) pauseBtnText.textContent = app.isPaused ? '恢复' : '暂停';

  const following = c.followLocal.checked;
  const recenterBtn = $('recenter');
  if (recenterBtn) recenterBtn.classList.toggle('active', following);
  const quickFollow = $('quickFollow');
  if (quickFollow) quickFollow.classList.toggle('active', following);

  const qVal = String(c.minLootQuality?.value || '0');
  document.querySelectorAll('.quality-pills .q-pill').forEach((btn) => {
    btn.classList.toggle('active', btn.dataset.quality === qVal);
  });

  const pVal = String(Math.max(0, Math.round(Number(c.minLootPrice.value) || 0)));
  document.querySelectorAll('.price-pills .p-pill').forEach((btn) => {
    btn.classList.toggle('active', btn.dataset.price === pVal);
  });

  const showGearRow = $('showGearRow');
  if (showGearRow) showGearRow.classList.toggle('is-disabled', !c.labels.checked);
  const hideEmptyRow = $('hideEmptyRow');
  if (hideEmptyRow) hideEmptyRow.classList.toggle('is-disabled', !c.containers.checked);
  const lootLabelsRow = $('lootLabelsRow');
  if (lootLabelsRow) lootLabelsRow.classList.toggle('is-disabled', !c.loot.checked && !c.containers.checked);
}

export function saveCfg() {
  const o = { camera: app.camera };
  for (const id of ids) {
    if (!c[id]) continue;
    o[id] = c[id].type === 'checkbox' ? c[id].checked : c[id].value;
  }
  try {
    localStorage.setItem(cfgKey, JSON.stringify(o));
  } catch {}
  applyUiState();
  renderHighLoot();
  draw();
}

function configNumber(value) {
  if (typeof value !== 'number' && !(typeof value === 'string' && value.trim())) return undefined;
  const number = Number(value);
  return Number.isFinite(number) ? number : undefined;
}

function configFlag(value, fallback) {
  if (value === true || value === 1 || value === '1' || value === 'true') return true;
  if (value === false || value === 0 || value === '0' || value === 'false') return false;
  return fallback;
}

export function loadCfg() {
  let o = {};
  try {
    const saved = JSON.parse(localStorage.getItem(cfgKey));
    if (saved && typeof saved === 'object' && !Array.isArray(saved)) o = saved;
  } catch {
    o = {};
  }
  for (const id of ids) {
    if (!c[id]) continue;
    if (c[id].type === 'checkbox') {
      c[id].checked = configFlag(o[id], DEFAULTS[id]);
    } else {
      c[id].value = String(configNumber(o[id]) ?? DEFAULTS[id]);
      if (c[id].tagName === 'SELECT' && !c[id].value) {
        c[id].value = String(DEFAULTS[id]);
      }
    }
  }
  for (const axis of ['u', 'v']) {
    const coordinate = configNumber(o.camera?.[axis]);
    if (coordinate !== undefined) app.camera[axis] = coordinate;
  }
  applyUiState();
}

export function resetCfg() {
  for (const id of ids) {
    if (!c[id]) continue;
    if (c[id].type === 'checkbox') c[id].checked = !!DEFAULTS[id];
    else c[id].value = String(DEFAULTS[id]);
  }
  app.camera.u = 0.5;
  app.camera.v = 0.5;
  saveCfg();
}

export function recenter() {
  c.followLocal.checked = true;
  const p = localPoint();
  if (p) {
    const u = worldToUV(p);
    app.camera.u = u.u;
    app.camera.v = u.v;
  }
  saveCfg();
}

export function fitMap() {
  c.followLocal.checked = false;
  c.zoom.value = '1';
  app.camera.u = 0.5;
  app.camera.v = 0.5;
  saveCfg();
}

export function stepZoom(delta) {
  c.zoom.value = clamp(Number(c.zoom.value) + delta, 1, 8).toFixed(1);
  saveCfg();
}

export function setActivePanel(name) {
  app.activePanel = name;
  const teamsOpen = name === 'teams';
  const settingsOpen = name === 'settings';
  teamsPanel.classList.toggle('hidden', !teamsOpen);
  teamsBtn.classList.toggle('active', teamsOpen);
  teamsBtn.setAttribute('aria-expanded', String(teamsOpen));
  settingsPanel.classList.toggle('hidden', !settingsOpen);
  settingsBtn.classList.toggle('active', settingsOpen);
  settingsBtn.setAttribute('aria-expanded', String(settingsOpen));
  document.body.classList.toggle('settings-open', settingsOpen);
}

export function focusActorOnMap(actorKey) {
  if (!actorKey) return;
  const target = rawPoints().find((p) => String(p.actor || '') === actorKey);
  if (!target) return;
  c.followLocal.checked = target.relation === 'local';
  const uv = worldToUV(target);
  app.camera.u = clamp(uv.u, 0, 1);
  app.camera.v = clamp(uv.v, 0, 1);
  saveCfg();
}

// 将最新 /api/state 同步到界面：刷新连接状态/统计、更新平滑目标、重绘侧栏与画布。
// 调用方：poll()；内部调用 loadActiveMap/updateSmoothTargets/renderHighLoot/renderTeams/draw。
export function updateUI() {
  if (!app.state) return;
  const wanted = resolveMap(app.state.mapKey, app.state.mapName);
  if (wanted.key !== app.activeMapKey) loadActiveMap(wanted);
  updateSmoothTargets(app.state.points);

  $('connDot').className = 'conn-dot ' + (app.state.driverOk ? 'ok' : 'bad');
  $('driver').className = 'badge ' + (app.state.driverOk ? 'ok' : 'bad');
  $('driver').textContent = app.state.driverOk ? '驱动正常' : '驱动未连接';
  $('version').className = 'badge ' + (app.state.versionOk ? 'ok' : 'bad');
  $('version').textContent = app.state.versionOk ? '版本匹配' : '版本待确认';
  $('fps').textContent = `帧 ${app.state.sequence}`;
  const roomBadge = $('roomBadge');
  if (roomBadge) roomBadge.textContent = `房间 ${app.state.roomId || ROOM_ID}`;

  const pts = rawPoints();
  const q = countRelations(pts);
  const nameCount = pts.filter((p) => p.player && p.playerNameValid).length;
  const healthCount = pts.filter((p) => p.player && p.vitalsValid).length;
  const weaponCount = pts.filter((p) => p.player && p.weaponValid).length;
  const equipmentCount = pts.filter((p) => p.player && p.equipmentValid).length;
  const data = [
    ['玩家', q.local + q.teammate + q.enemy + q.player],
    ['敌人', q.enemy],
    ['队友', q.teammate],
    ['地面物资', Math.max(0, (app.state.lootCount || 0) - (app.state.lootContainerCount || 0))],
    ['物资容器', app.state.lootContainerCount || 0],
    ['物资反射', app.state.lootMetadataReady ? '就绪' : '未就绪'],
    ['姓名数据', nameCount],
    ['生命数据', healthCount],
    ['武器数据', weaponCount],
    ['装备数据', equipmentCount],
    ['本地Team', app.state.localTeam],
    ['队伍数', new Set(pts.filter((p) => p.player).map((p) => Number(p.teamId) || 0)).size],
    ['解密', app.state.decoded],
    ['失败', app.state.failed]
  ];
  $('stats').innerHTML = data.map((x) => `<div class="stat"><b>${x[1]}</b><small>${x[0]}</small></div>`).join('');
  renderHighLoot();
  renderTeams(pts);
  draw();
}

// 按 refreshRate 限制串行轮询 /api/state，按 sequence 去重并在暂停时保持画面；
// 调用方：boot()；成功后调用 updateUI()，异常时 500ms 退避避免断开时刷爆请求。
let pollTimer = 0;
let pollInFlight = false;

function schedulePoll(delayMs) {
  if (pollTimer) {
    clearTimeout(pollTimer);
    pollTimer = 0;
  }
  pollTimer = setTimeout(() => {
    pollTimer = 0;
    poll();
  }, Math.max(0, delayMs));
}

export async function poll() {
  if (pollInFlight) return;
  pollInFlight = true;
  const started = performance.now();
  let failed = false;
  try {
    const headers = ACCESS_TOKEN ? { Authorization: `Bearer ${ACCESS_TOKEN}` } : {};
    const r = await fetch(`/api/state?room=${encodeURIComponent(ROOM_ID)}`, { cache: 'no-store', headers });
    if (!r.ok) throw new Error('http ' + r.status);
    const n = await r.json();
    if (!app.isPaused) {
      if (n.sequence < app.lastSeq) app.lastSeq = -1;
      if (n.sequence > app.lastSeq) {
        app.state = n;
        app.lastSeq = n.sequence;
        updateUI();
      }
    }
  } catch {
    failed = true;
    $('connDot').className = 'conn-dot bad';
    $('driver').className = 'badge bad';
    $('driver').textContent = '驱动未连接';
  } finally {
    pollInFlight = false;
    const rate = clamp(Number(c.refreshRate?.value) || 15, 1, 60);
    const intervalMs = 1000 / rate;
    const elapsed = performance.now() - started;
    schedulePoll(failed ? Math.max(intervalMs, 500) : Math.max(0, intervalMs - elapsed));
  }
}

const beijingClock = new Intl.DateTimeFormat('zh-CN', {
  timeZone: 'Asia/Shanghai',
  year: 'numeric',
  month: '2-digit',
  day: '2-digit',
  hour: '2-digit',
  minute: '2-digit',
  second: '2-digit',
  hourCycle: 'h23'
});

export function updateBeijingTime() {
  const el = $('beijingTime');
  if (!el) return;
  const parts = Object.fromEntries(
    beijingClock
      .formatToParts(new Date())
      .filter((p) => p.type !== 'literal')
      .map((p) => [p.type, p.value])
  );
  el.textContent = `${parts.year}-${parts.month}-${parts.day} ${parts.hour}:${parts.minute}:${parts.second}`;
}

// 绑定画布交互、顶栏按钮、浮动面板与配置控件；由 boot() 调用一次。
export function bindEvents() {
  canvas.addEventListener('mousemove', (e) => {
    if (app.drag) {
      const r = canvas._rect;
      if (r) {
        app.camera.u = clamp(app.drag.u - (e.clientX - app.drag.x) / r.w, 0, 1);
        app.camera.v = clamp(app.drag.v - (e.clientY - app.drag.y) / r.h, 0, 1);
        draw();
      }
      return;
    }
    if (!app.state) return;

    const b = canvas.getBoundingClientRect();
    const x = e.clientX - b.left;
    const y = e.clientY - b.top;
    let best = null;
    let d0 = 180;
    for (const p of visiblePoints()) {
      if (p._sx == null) continue;
      const d = (p._sx - x) ** 2 + (p._sy - y) ** 2;
      if (d < d0) {
        d0 = d;
        best = p;
      }
    }
    const t = $('tooltip');
    if (!best) {
      t.classList.add('hidden');
      return;
    }

    const region = nearestRegion(best);
    const dist = Number.isFinite(best.distanceM) && best.distanceM >= 0 ? best.distanceM.toFixed(1) + ' 米' : '未知';

    if (best.loot) {
      if (best.lootContainer) {
        const status = best.lootEmpty ? '已清空' : '可搜索 / 未清空';
        t.innerHTML = `<b style="color:${color(best)}">物资容器</b><br>容器状态：${status}<br>区域：${htmlEscape(region || '未知')}<br>距离：${dist}<br>坐标：${best.x.toFixed(1)}, ${best.y.toFixed(1)}, ${best.z.toFixed(1)}`;
      } else {
        const q = lootQuality(best);
        const quality = q ? ['未知', '白色', '绿色', '蓝色', '紫色', '金色', '红色'][q] : '未收录';
        const quantity = best.lootStack > 0 ? String(best.lootStack) : '未知';
        const durability = best.lootDurability > 0 ? String(best.lootDurability) : '无耐久属性';
        const val = lootTotalPrice(best);
        const priceLine = val > 0 ? `<br>参考价值：<span style="color:#ffd15c">${formatPrice(val)}</span>` : '';
        t.innerHTML = `<b style="color:${color(best)}">地面物资：${htmlEscape(lootName(best))}</b>${priceLine}<br>物资ID：${htmlEscape(best.lootId || '未知')}<br>品质：${quality}<br>数量：${quantity}<br>耐久：${durability}<br>区域：${htmlEscape(region || '未知')}<br>距离：${dist}<br>坐标：${best.x.toFixed(1)}, ${best.y.toFixed(1)}, ${best.z.toFixed(1)}`;
      }
    } else {
      const rel =
        best.relation === 'local'
          ? '本人'
          : best.relation === 'teammate'
            ? '队友'
            : best.relation === 'enemy'
              ? '敌人'
              : '玩家';
      const playerName = best.playerNameValid && best.playerName ? htmlEscape(best.playerName) : '未知';
      const hero = htmlEscape(heroName(best));
      const hp = best.vitalsValid ? `${best.health.toFixed(0)} / ${best.maxHealth.toFixed(0)}` : '未知';
      const armor = best.armorValid
        ? best.maxArmor > 0
          ? `<span style="color:${levelColor(best.armorLevel)}">${Math.max(0, best.armor).toFixed(0)}</span>`
          : '无甲'
        : '未知';
      const helmet = best.helmetValid
        ? best.maxHelmet > 0
          ? `<span style="color:${levelColor(best.helmetLevel)}">${Math.max(0, best.helmet).toFixed(0)}</span>`
          : '无头盔'
        : '未知';
      const weapon = best.weaponValid
        ? `<span style="color:${weaponColor(best)}">${htmlEscape(weaponName(best))}</span>`
        : 'unknown';
      const equipment = htmlEscape(equipmentText(best));
      const heading = best.headingValid ? `${Number(best.yawDeg).toFixed(0)} deg` : 'unknown';
      t.innerHTML = `<b style="color:${color(best)}">${rel}：${playerName}</b><br>干员：${hero}<br>Team：${best.teamId}<br>区域：${htmlEscape(region || '未知')}<br>距离：${dist}<br>血量：<span style="color:${healthColor(best)}">${hp}</span><br>护甲：${armor}<br>头盔：${helmet}<br>手持武器：${weapon}<br>携行装备：${equipment}<br>朝向：${heading}<br>坐标：${best.x.toFixed(1)}, ${best.y.toFixed(1)}, ${best.z.toFixed(1)}`;
    }

    t.classList.remove('hidden');
    const pad = 12;
    const tw = t.offsetWidth || 220;
    const th = t.offsetHeight || 160;
    let left = e.clientX + 14;
    let top = e.clientY + 14;
    if (left + tw + pad > window.innerWidth) left = Math.max(pad, e.clientX - tw - 14);
    if (top + th + pad > window.innerHeight) top = Math.max(pad, e.clientY - th - 14);
    t.style.left = left + 'px';
    t.style.top = top + 'px';
  });

  canvas.addEventListener('mouseleave', () => {
    $('tooltip').classList.add('hidden');
    app.drag = null;
  });

  canvas.addEventListener('pointerdown', (e) => {
    c.followLocal.checked = false;
    app.drag = { x: e.clientX, y: e.clientY, u: app.camera.u, v: app.camera.v };
    canvas.setPointerCapture(e.pointerId);
    saveCfg();
  });

  canvas.addEventListener('pointerup', (e) => {
    app.drag = null;
    try {
      canvas.releasePointerCapture(e.pointerId);
    } catch {}
    saveCfg();
  });

  canvas.addEventListener(
    'wheel',
    (e) => {
      e.preventDefault();
      c.zoom.value = clamp(Number(c.zoom.value) + (e.deltaY < 0 ? 0.35 : -0.35), 1, 8).toFixed(1);
      saveCfg();
    },
    { passive: false }
  );

  canvas.addEventListener('dblclick', () => recenter());

  // Dock & quick controls
  $('recenter').onclick = recenter;
  $('fitMap').onclick = fitMap;
  $('zoomIn').onclick = () => stepZoom(0.4);
  $('zoomOut').onclick = () => stepZoom(-0.4);
  $('quickFollow').onclick = () => {
    if (c.followLocal.checked) {
      c.followLocal.checked = false;
      saveCfg();
    } else {
      recenter();
    }
  };
  $('pauseBtn').onclick = () => {
    app.isPaused = !app.isPaused;
    applyUiState();
  };

  // Floating popovers (Teams & Settings)
  teamsBtn.onclick = () => setActivePanel(app.activePanel === 'teams' ? null : 'teams');
  $('closeTeams').onclick = () => setActivePanel(null);
  settingsBtn.onclick = () => setActivePanel(app.activePanel === 'settings' ? null : 'settings');
  $('closeSettings').onclick = () => setActivePanel(null);

  document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape' && app.activePanel) {
      setActivePanel(null);
    }
  });

  document.querySelectorAll('.settings-tabs .tab-btn').forEach((btn) => {
    btn.addEventListener('click', () => {
      const target = btn.dataset.tab;
      document.querySelectorAll('.settings-tabs .tab-btn').forEach((b) => {
        const active = b === btn;
        b.classList.toggle('active', active);
        b.setAttribute('aria-selected', String(active));
      });
      document.querySelectorAll('.settings-body .tab-panel').forEach((panel) => {
        panel.classList.toggle('active', panel.dataset.tabPanel === target);
      });
    });
  });

  // Quality preset quick pills
  document.querySelectorAll('.quality-pills .q-pill').forEach((btn) => {
    btn.addEventListener('click', () => {
      c.minLootQuality.value = btn.dataset.quality || '0';
      saveCfg();
    });
  });

  // Price preset quick pills
  document.querySelectorAll('.price-pills .p-pill').forEach((btn) => {
    btn.addEventListener('click', () => {
      c.minLootPrice.value = btn.dataset.price || '0';
      saveCfg();
    });
  });

  $('resetCfg').onclick = resetCfg;

  // High-value loot fold toggle
  $('toggleHighLootFold').onclick = () => {
    const card = $('osdHighLoot');
    const folded = card.classList.toggle('folded');
    $('toggleHighLootFold').setAttribute('aria-expanded', String(!folded));
  };

  $('highLootList').addEventListener('click', (e) => {
    const row = e.target.closest('.hl-row');
    if (row) focusActorOnMap(row.dataset.actor);
  });

  $('teamsList').addEventListener('click', (e) => {
    const card = e.target.closest('.player-card');
    if (card) focusActorOnMap(card.dataset.actor);
  });

  // Bind config inputs
  for (const id of ids) {
    if (!c[id]) continue;
    c[id].addEventListener('input', saveCfg);
    if (c[id].tagName === 'SELECT' || c[id].type === 'checkbox') {
      c[id].addEventListener('change', saveCfg);
    }
  }
  if (c.refreshRate) {
    c.refreshRate.addEventListener('change', () => {
      if (!pollInFlight && pollTimer) schedulePoll(0);
    });
  }
}

// 页面启动流程：注册资源回调 -> loadAssets -> bindEvents -> 时间 -> loadCfg
// -> 初始地图 -> poll；轮询频率由 refreshRate 控件决定。
// 调用方：web/radar.js 入口模块。
export function boot() {
  document.title = `三角洲 · 多地图网页雷达 · 房间 ${ROOM_ID}`;
  const roomBadge = $('roomBadge');
  if (roomBadge) roomBadge.textContent = `房间 ${ROOM_ID}`;
  setAssetsChanged(() => {
    renderHighLoot();
    draw();
  });
  loadAssets();
  bindEvents();
  updateBeijingTime();
  setInterval(updateBeijingTime, 1000);
  loadCfg();
  loadActiveMap(MAPS.daba, true);
  resize();
  poll();
}
