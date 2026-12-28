// 画布渲染模块：负责地图加载/缩放平移视图计算、玩家/物资标记、标签布局、
// 平滑移动插值与主绘制循环。调用关系：
//   ui.js updateUI()/poll() -> loadActiveMap()/updateSmoothTargets()
//   render.js smoothStep()/resize()/loadActiveMap() -> draw()
//   draw() -> visiblePoints()（logic.js）/ drawMarker() / drawLabels() 并刷新 OSD 数值。
import { $, canvas, ctx, c } from './dom.js';
import { app } from './state.js';
import {
  clamp,
  rawPoints,
  visiblePoints,
  worldToUV,
  localPoint,
  nearestRegion,
  labelSegments,
  color,
  healthRing,
  markerRadius,
  isIncapacitated,
  shortName,
  countRelations
} from './logic.js';
import { avatarFor, heroName } from './assets.js';
import { headingCanvasDeg } from './constants.js';

export function updateSmoothTargets(points) {
  // 以 actor 为键记录目标坐标；目标消失 1.5 秒后才删除，短暂缺帧不会产生跳变。
  const now = performance.now();
  const seen = new Set();
  for (const p of points || []) {
    if (!p.player) continue;
    const k = String(p.actor);
    const q = app.smoothPos.get(k) || { x: p.x, y: p.y, z: p.z, tx: p.x, ty: p.y, tz: p.z, seen: now };
    q.tx = p.x;
    q.ty = p.y;
    q.tz = p.z;
    q.seen = now;
    app.smoothPos.set(k, q);
    seen.add(k);
  }
  for (const [k, q] of app.smoothPos) {
    if (!seen.has(k) && now - q.seen > 1500) app.smoothPos.delete(k);
  }
  if (!app.smoothRaf) {
    app.smoothLast = now;
    app.smoothRaf = requestAnimationFrame(smoothStep);
  }
}

function smoothStep(now) {
  const dt = Math.min((now - app.smoothLast) / 1000, 0.25) || 0.016;
  const a = 1 - Math.exp(-dt / 0.12);
  app.smoothLast = now;
  let active = false;
  for (const q of app.smoothPos.values()) {
    const dx = q.tx - q.x;
    const dy = q.ty - q.y;
    const dz = q.tz - q.z;
    if (Math.hypot(dx, dy) > 5000) {
      q.x = q.tx;
      q.y = q.ty;
      q.z = q.tz;
    } else if (Math.abs(dx) + Math.abs(dy) + Math.abs(dz) > 0.05) {
      q.x += dx * a;
      q.y += dy * a;
      q.z += dz * a;
      active = true;
    } else {
      q.x = q.tx;
      q.y = q.ty;
      q.z = q.tz;
    }
  }
  draw();
  app.smoothRaf = active ? requestAnimationFrame(smoothStep) : 0;
}

// 切换当前底图并重置相机；加载成功/失败后调用 draw()；
// 调用方：ui.js boot()/updateUI()。
export function loadActiveMap(map, force = false) {
  if (map.key === 'unknown') {
    const lp = (app.state?.points || []).find((p) => p.local);
    if (lp) map = { ...map, centerX: lp.x, centerY: -lp.y };
  }
  if (!force && app.activeMapKey === map.key && app.mapImg) return;
  app.activeMap = map;
  app.activeMapKey = map.key;
  app.camera.u = 0.5;
  app.camera.v = 0.5;

  const mapNameEl = $('osdMapName');
  if (mapNameEl) mapNameEl.textContent = map.name;
  const subtitle = $('settingsSubtitle');
  if (subtitle) subtitle.textContent = `${map.name} · 自动校准`;

  const hint = $('mapHint');
  const badge = $('mapState');
  if (!map.image) {
    app.mapImg = null;
    hint.classList.remove('hidden');
    hint.textContent = '当前场景尚无匹配底图，已启用坐标网格回退';
    badge.className = 'badge bad';
    badge.textContent = '未知地图';
    draw();
    return;
  }
  const i = new Image();
  i.onload = () => {
    app.mapImg = i;
    hint.classList.add('hidden');
    badge.className = 'badge ok';
    badge.textContent = map.name + '地图';
    draw();
  };
  i.onerror = () => {
    app.mapImg = null;
    hint.classList.remove('hidden');
    hint.textContent = map.name + '底图加载失败，已启用坐标网格回退';
    badge.className = 'badge bad';
    badge.textContent = '地图失败';
    draw();
  };
  i.src = map.image + '?v=1';
  app.mapImg = i;
}

export function resize() {
  // 画布尺寸跟随 CSS 布局和设备像素比；绘制坐标仍使用逻辑像素，
  // 通过 ctx 变换放大，避免高分屏文字与线条变糊。
  const r = canvas.getBoundingClientRect();
  const d = devicePixelRatio || 1;
  canvas.width = Math.round(r.width * d);
  canvas.height = Math.round(r.height * d);
  ctx.setTransform(d, 0, 0, d, 0, 0);
  draw();
}
addEventListener('resize', resize);

export function fitSize(w, h, iw, ih, zoom) {
  // contain 方式把底图放入可视区，再应用用户缩放倍数。
  const s = Math.min(w / iw, h / ih) * zoom;
  return { w: iw * s, h: ih * s };
}

export function viewRect(w, h) {
  // 跟随本地玩家时直接更新归一化相机中心；否则使用用户拖拽后的 u/v。
  const iw = app.mapImg?.naturalWidth || app.activeMap.sheetW * 8;
  const ih = app.mapImg?.naturalHeight || app.activeMap.sheetH * 8;
  const zoom = Number(c.zoom.value) || 1;
  const size = fitSize(w, h, iw, ih, zoom);
  let centre = { u: app.camera.u, v: app.camera.v };
  if (c.followLocal.checked) {
    const lp = localPoint();
    if (lp) {
      centre = worldToUV(lp);
      app.camera.u = centre.u;
      app.camera.v = centre.v;
    }
  }
  let x = w / 2 - centre.u * size.w;
  let y = h / 2 - centre.v * size.h;
  if (size.w >= w) x = clamp(x, w - size.w, 0);
  else x = (w - size.w) / 2;
  if (size.h >= h) y = clamp(y, h - size.h, 0);
  else y = (h - size.h) / 2;
  return { x, y, w: size.w, h: size.h, centre };
}

// 绘制单个标记：玩家头像 100% 圆形裁剪、朝向箭头、迷雾 ? 叠加、血量外圈；
// 物资/容器绘制菱形/方块；调用方：draw()。
export function drawMarker(p, x, y) {
  ctx.save();
  ctx.translate(x, y);
  if (p.player) {
    const radius = markerRadius(p);
    const border = color(p);
    const img = avatarFor(p);
    const incap = isIncapacitated(p);
    const ring = healthRing(p);
    const lw = Math.max(2.5, Math.round(radius * 0.25));

    if (c.showHeading.checked && p.headingValid && Number.isFinite(p.yawDeg)) {
      const tip = radius + Math.max(6, radius * 0.6);
      const base = radius + Math.max(3, radius * 0.25);
      const half = Math.max(3, radius * 0.25);
      ctx.save();
      ctx.rotate((headingCanvasDeg(p.yawDeg, app.activeMap.rotate) * Math.PI) / 180);
      ctx.beginPath();
      ctx.moveTo(tip, 0);
      ctx.lineTo(base, -half);
      ctx.lineTo(base, half);
      ctx.closePath();
      ctx.fillStyle = border;
      ctx.fill();
      ctx.restore();
    }

    ctx.beginPath();
    ctx.arc(0, 0, radius, 0, Math.PI * 2);
    ctx.fillStyle = '#0b1720';
    ctx.fill();

    if (img) {
      ctx.save();
      ctx.beginPath();
      ctx.arc(0, 0, radius - 1, 0, Math.PI * 2);
      ctx.clip();
      if (incap) ctx.filter = 'grayscale(1) brightness(.78)';
      const iw = img.naturalWidth || img.width;
      const ih = img.naturalHeight || img.height;
      const side = Math.min(iw, ih);
      const sx = (iw - side) / 2;
      const sy = (ih - side) * 0.5;
      ctx.drawImage(img, sx, sy, side, side, -radius, -radius, radius * 2, radius * 2);
      ctx.restore();

      if (incap) {
        ctx.save();
        ctx.beginPath();
        ctx.arc(0, 0, radius - 1, 0, Math.PI * 2);
        ctx.fillStyle = 'rgba(123,135,144,.46)';
        ctx.fill();
        ctx.restore();
      }
    } else {
      ctx.save();
      ctx.globalAlpha = 0.72;
      ctx.beginPath();
      ctx.arc(0, 0, radius - 1, 0, Math.PI * 2);
      ctx.fillStyle = border;
      ctx.fill();
      ctx.globalAlpha = 1;
      ctx.fillStyle = '#fff';
      ctx.font = `bold ${Math.round(radius * 0.9)}px "Microsoft YaHei",sans-serif`;
      ctx.textAlign = 'center';
      ctx.textBaseline = 'middle';
      const mark = Array.from(shortName(p) || heroName(p) || '?')[0] || '?';
      ctx.fillText(mark, 0, 0.5);
      ctx.restore();
    }

    if (p._fog) {
      ctx.save();
      ctx.fillStyle = 'rgba(255,255,255,.65)';
      ctx.strokeStyle = 'rgba(4,14,22,.5)';
      ctx.lineWidth = Math.max(2, radius * 0.09);
      ctx.font = `bold ${Math.round(radius * 1.35)}px "Microsoft YaHei",sans-serif`;
      ctx.textAlign = 'center';
      ctx.textBaseline = 'middle';
      ctx.strokeText('?', 0, 1);
      ctx.fillText('?', 0, 1);
      ctx.restore();
    }

    ctx.beginPath();
    ctx.arc(0, 0, radius, 0, Math.PI * 2);
    ctx.strokeStyle = ring.base;
    ctx.lineWidth = lw;
    ctx.stroke();

    if (ring.f != null && ring.f > 0) {
      ctx.beginPath();
      ctx.arc(0, 0, radius, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * ring.f);
      ctx.strokeStyle = ring.fill;
      ctx.lineWidth = lw;
      ctx.stroke();
    }

    if (p.local) {
      ctx.beginPath();
      ctx.arc(0, 0, radius + lw, 0, Math.PI * 2);
      ctx.strokeStyle = incap ? 'rgba(190,200,208,.55)' : 'rgba(255,255,255,.65)';
      ctx.lineWidth = 1;
      ctx.stroke();
    }
  } else {
    ctx.fillStyle = color(p);
    ctx.strokeStyle = '#061019';
    ctx.lineWidth = 2;
    ctx.beginPath();
    if (p.loot) {
      if (p.lootContainer) ctx.rect(-5, -4, 10, 8);
      else {
        ctx.moveTo(0, -6);
        ctx.lineTo(6, 0);
        ctx.lineTo(0, 6);
        ctx.lineTo(-6, 0);
        ctx.closePath();
      }
    } else {
      ctx.rect(-3, -3, 6, 6);
    }
    ctx.fill();
    ctx.stroke();
  }
  ctx.restore();
}

export function drawLabels(items) {
  const occupied = [];
  const hits = (box) => occupied.some((o) => !(box.r < o.l || box.l > o.r || box.b < o.t || box.t > o.b));
  const pFonts = ['bold 12px "Microsoft YaHei",Consolas,sans-serif', 'bold 11px "Microsoft YaHei",Consolas,sans-serif'];
  const lFonts = ['bold 11px "Microsoft YaHei",Consolas,sans-serif'];
  const sorted = items.sort(
    (a, b) =>
      (a.p.local ? -3 : a.p.relation === 'teammate' ? -2 : a.p.player ? -1 : 0) -
      (b.p.local ? -3 : b.p.relation === 'teammate' ? -2 : b.p.player ? -1 : 0)
  );
  ctx.save();
  ctx.textAlign = 'left';
  ctx.textBaseline = 'alphabetic';
  ctx.lineJoin = 'round';
  ctx.miterLimit = 2;
  ctx.strokeStyle = 'rgba(4, 10, 16, 0.92)';
  ctx.lineWidth = 3.2;
  for (const q of sorted) {
    const lines = labelSegments(q.p);
    const fonts = q.p.player ? pFonts : lFonts;
    const lw = lines.map((segs, i) => {
      ctx.font = fonts[i] || fonts[fonts.length - 1];
      return segs.reduce((s, seg) => s + ctx.measureText(seg.t).width, 0);
    });
    const lh1 = q.p.player ? 15 : 14;
    const lh2 = lines.length > 1 ? 14 : 0;
    const th = lh1 + lh2;
    const tw = Math.max(...lw) + 4;
    const gapAbove = q.p.player ? markerRadius(q.p) + 11 : 9;
    const gapBelow = q.p.player ? markerRadius(q.p) + 10 : 9;
    const boxAbove = { l: q.x - tw / 2, r: q.x + tw / 2, t: q.y - gapAbove - th, b: q.y - gapAbove };
    const boxBelow = { l: q.x - tw / 2, r: q.x + tw / 2, t: q.y + gapBelow, b: q.y + gapBelow + th };
    let box;
    if (!hits(boxAbove)) box = boxAbove;
    else if (!hits(boxBelow)) box = boxBelow;
    else if (q.p.local) box = boxAbove;
    else continue;
    occupied.push(box);

    lines.forEach((segs, li) => {
      ctx.font = fonts[li] || fonts[fonts.length - 1];
      let sx = q.x - lw[li] / 2;
      const baselineY = box.t + (li ? lh1 + 11 : q.p.player ? 12 : 11);
      for (const seg of segs) {
        ctx.strokeText(seg.t, sx, baselineY);
        ctx.fillStyle = seg.c || '#fff';
        ctx.fillText(seg.t, sx, baselineY);
        sx += ctx.measureText(seg.t).width;
      }
    });
  }
  ctx.restore();
}

// 主绘制循环：背景/底图 -> 可见点坐标映射 -> drawMarker/drawLabels -> 刷新 OSD 数值；
// 调用方：smoothStep()/resize()/loadActiveMap()/ui.js updateUI()。
export function draw() {
  const w = canvas.clientWidth;
  const h = canvas.clientHeight;
  if (!w || !h) return;

  ctx.clearRect(0, 0, w, h);
  ctx.fillStyle = '#06111a';
  ctx.fillRect(0, 0, w, h);

  const r = viewRect(w, h);
  canvas._rect = r;

  if (app.mapImg?.complete && app.mapImg.naturalWidth) {
    ctx.globalAlpha = Number(c.mapOpacity.value);
    ctx.imageSmoothingEnabled = true;
    ctx.drawImage(app.mapImg, r.x, r.y, r.w, r.h);
    ctx.globalAlpha = 1;
  } else {
    ctx.save();
    ctx.strokeStyle = 'rgba(90,150,180,.22)';
    ctx.lineWidth = 1;
    for (let k = 0; k <= 10; k++) {
      const gx = r.x + (r.w * k) / 10;
      const gy = r.y + (r.h * k) / 10;
      ctx.beginPath();
      ctx.moveTo(gx, r.y);
      ctx.lineTo(gx, r.y + r.h);
      ctx.stroke();
      ctx.beginPath();
      ctx.moveTo(r.x, gy);
      ctx.lineTo(r.x + r.w, gy);
      ctx.stroke();
    }
    ctx.restore();
  }

  const pts = visiblePoints();
  const outside = [];
  const labels = [];

  for (const p of pts) {
    const uv = worldToUV(p);
    p._outside = uv.u < 0 || uv.u > 1 || uv.v < 0 || uv.v > 1;
    if (p._outside && !c.outliers.checked) {
      outside.push(p);
      continue;
    }
    const x = r.x + uv.u * r.w;
    const y = r.y + uv.v * r.h;
    p._sx = x;
    p._sy = y;
    if (x < -20 || y < -20 || x > w + 20 || y > h + 20) continue;
    drawMarker(p, x, y);
    if ((c.labels.checked && p.player && !isIncapacitated(p)) || (c.lootLabels.checked && p.loot)) {
      labels.push({ p, x, y });
    }
  }
  drawLabels(labels);

  // Update OSD readouts
  const allPts = rawPoints();
  const counts = countRelations(allPts);
  const lp = localPoint();
  const region = lp ? nearestRegion(lp) : '';
  const fogCount = pts.filter((p) => p._fog).length;
  const zoomStr = Number(c.zoom.value).toFixed(1) + '×';
  const totalPlayers = counts.local + counts.teammate + counts.enemy + counts.player;
  const containerCount = app.state?.lootContainerCount || 0;
  const lootGroundCount = Math.max(0, (app.state?.lootCount || 0) - containerCount);

  const setText = (id, val) => {
    const el = $(id);
    if (el) el.textContent = val;
  };

  setText('osdMapName', app.activeMap.name);
  const regionEl = $('osdRegion');
  if (regionEl) {
    regionEl.textContent = region;
    regionEl.classList.toggle('hidden', !region);
  }

  setText('osdEnemyCount', counts.enemy);
  setText('osdMateCount', counts.teammate);
  setText('osdPlayerCount', totalPlayers);
  setText('osdLootCount', lootGroundCount);
  setText('osdContainerCount', containerCount);
  setText('osdFogCount', fogCount);
  setText('osdOutsideCount', outside.length);
  setText('osdLocalTeam', app.state?.localTeam ?? -1);
  setText('osdZoomVal', zoomStr);
  setText('quickZoomVal', zoomStr);
  setText('zoomVal', zoomStr);
  setText('opacityVal', Math.round(Number(c.mapOpacity.value) * 100) + '%');
}
