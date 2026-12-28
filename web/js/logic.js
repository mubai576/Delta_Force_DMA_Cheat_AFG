// 纯逻辑/共享状态计算模块：坐标缓存与迷雾处理、可见性过滤、队伍颜色、
// 血量环、标签文本、位置坐标换算与区域匹配。
// 调用关系：render.js（绘制/命中测试）与 panels.js/ui.js 都从这里读取派生数据；
// 本模块读取 app.state、dom.c 以及 assets.js 的资源查询结果。
import { POSITION_CACHE_MS, TEAM_COLORS, qualityColors } from './constants.js';
import { c } from './dom.js';
import { app } from './state.js';
import {
  lootQuality,
  lootTotalPrice,
  lootName,
  levelColor,
  helmetDurability,
  armorDurability,
  weaponLabel
} from './assets.js';

export const clamp = (v, a, b) => Math.max(a, Math.min(b, v));

export function teamColor(id) {
  const n = Number(id);
  return Number.isFinite(n) && n > 0 ? TEAM_COLORS[(Math.trunc(n) - 1) % TEAM_COLORS.length] : '#8aa5b3';
}

export function pointKey(p) {
  return (
    String(p.actor || '') ||
    `${p.relation || ''}|${p.teamId || ''}|${p.playerName || ''}|${p.lootId || ''}|${p.lootContainer ? 'c' : 'l'}`
  );
}

export function positionValid(p, lim) {
  return (
    Number.isFinite(p.x) &&
    Number.isFinite(p.y) &&
    Number.isFinite(p.z) &&
    (!lim || (Math.abs(p.x) <= lim && Math.abs(p.y) <= lim && Math.abs(p.z) <= lim))
  );
}

export function renderXYZ(p) {
  if (p._positionCached) return p;
  const q = p.player ? app.smoothPos.get(String(p.actor)) : null;
  return q || p;
}

export function nearestRegion(p) {
  const q = renderXYZ(p);
  const wx = q.x + app.activeMap.originX;
  const wy = q.y + app.activeMap.originY;
  let best = null;
  let dist = Infinity;
  for (const r of app.activeMap.regions || []) {
    const d = (wx - r.x) ** 2 + (wy - r.y) ** 2;
    if (d < dist) {
      dist = d;
      best = r;
    }
  }
  return best ? best.name : '';
}

// 原始点视图：校验坐标并写入缓存；坐标越界时复用最后有效缓存并标记 _positionCached/_fog。
// 调用方：visiblePoints()/localPoint()/panels.js/ui.js；缓存 key 消失超过 TTL 才清理。
export function rawPoints() {
  if (!app.state) return [];
  const lim = Number(c.positionLimit.value);
  const now = performance.now();
  const seen = new Set();
  const out = [];
  for (const p of app.state.points || []) {
    const k = pointKey(p);
    seen.add(k);
    if (positionValid(p, lim)) {
      app.positionCache.set(k, { p: { ...p }, t: now });
      out.push(p);
    } else {
      const rec = app.positionCache.get(k);
      if (rec) out.push({ ...p, x: rec.p.x, y: rec.p.y, z: rec.p.z, _positionCached: true, _fog: true });
    }
  }
  for (const [k, rec] of app.positionCache) {
    if (!seen.has(k) && now - rec.t > POSITION_CACHE_MS) app.positionCache.delete(k);
  }
  return out;
}

// 按面板开关（物资/容器/死亡/迷雾/最低价值）过滤点位；调用方：visiblePoints()/renderHighLoot()。
export function relationVisible(p) {
  if (p.loot) {
    if (p.lootContainer) {
      if (!c.containers.checked || (c.hideEmptyContainers.checked && p.lootEmpty)) return false;
    } else if (!c.loot.checked) {
      return false;
    }
    const minQ = Number(c.minLootQuality?.value) || 0;
    if (!p.lootContainer && minQ > 0 && lootQuality(p) < minQ) return false;
    const minP = Math.max(0, Number(c.minLootPrice?.value) || 0);
    if (minP > 0) {
      const val = lootTotalPrice(p);
      if (!p.lootContainer) {
        if (val < minP) return false;
      } else if (val > 0 && val < minP) {
        return false;
      }
    }
    return true;
  }
  if (!p.player) return false;
  if (!c.showDead.checked && isIncapacitated(p)) return false;
  if (!c.showFog.checked && p._fog) return false;
  return true;
}

export function visiblePoints() {
  return rawPoints().filter(relationVisible);
}

// 游戏世界坐标 -> 当前地图归一化 UV（含旋转与 DABA 校准偏移）；
// 调用方：render.js 绘制/viewRect 跟随、ui.js 定位与提示框。
export function worldToUV(p) {
  const q = renderXYZ(p);
  const m = app.activeMap;
  const wx = q.x + m.originX;
  const wy = q.y + m.originY;
  const bj = 128;
  const xB = m.width / bj;
  const yB = m.height / bj;
  let lng, lat;
  if (m.rotate < 0) {
    lng = bj + (m.centerY + wy) / yB;
    lat = -bj - (m.centerX - wx) / xB;
  } else if (m.rotate) {
    lng = bj - (m.centerY + wy) / yB;
    lat = -bj + (m.centerX - wx) / xB;
  } else {
    lng = bj - (m.centerX - wx) / xB;
    lat = -bj - (m.centerY + wy) / yB;
  }
  return { u: lng / m.sheetW + (m.shiftU || 0), v: -lat / m.sheetH + (m.shiftV || 0), lng, lat };
}

export function localPoint() {
  return rawPoints().find((p) => p.relation === 'local');
}

export function isIncapacitated(p) {
  return !!(p.player && p.vitalsValid && Number.isFinite(p.health) && p.health <= 0);
}

export function markerRadius() {
  return clamp(Number(c.markerSize?.value) || 16, 10, 24);
}

export function healthFraction(p) {
  if (!p.player || !p.vitalsValid || !(p.maxHealth > 0)) return null;
  return Math.max(0, Math.min(1, p.health / p.maxHealth));
}

// 血量外圈配色：剩余血量队伍色、损失血量灰色；未知生命值返回 null 并使用纯队伍色。
// 调用方：render.js drawMarker()。
export function healthRing(p) {
  const f = healthFraction(p);
  const col = color(p);
  return { f, base: f == null ? col : '#8a969e', fill: col };
}

// 标记主色：阵亡/倒地灰色、物资品质色、玩家按 TeamId 映射 TEAM_COLORS；
// 调用方：healthRing()/drawMarker()/renderTeams()/tooltip。
export function color(p) {
  if (isIncapacitated(p)) return '#8a969e';
  if (p.loot) return p.lootContainer ? '#ffb84d' : qualityColors[lootQuality(p)] || '#d9edf8';
  if (p.player) return Number(p.teamId) > 0 ? teamColor(p.teamId) : '#e5edf2';
  return '#45d6ff';
}

export function healthColor(p) {
  // 血条文本颜色按 60%/30% 两档预警；生命数据缺失时使用中性灰蓝。
  if (isIncapacitated(p)) return '#7b8790';
  if (!p.vitalsValid || !p.maxHealth) return '#8aa5b3';
  const q = p.health / p.maxHealth;
  return q > 0.6 ? '#48e98a' : q > 0.3 ? '#ffd166' : '#ff5368';
}

export function labelSegments(p) {
  // 第一行显示名称/距离，第二行按 showGear 组合头盔、护甲与当前武器颜色。
  if (p.loot) return [[{ t: labelText(p), c: color(p) }]];
  const lines = [[{ t: labelText(p), c: '#fff' }]];
  if (c.showGear?.checked) {
    const second = [helmetDurability(p), { t: '|', c: '#9fb4c2' }, armorDurability(p)];
    const weapon = weaponLabel(p);
    if (weapon) second.push({ t: ' ', c: '#fff' }, weapon);
    lines.push(second);
  }
  return lines;
}

export function shortName(p) {
  if (!p.playerNameValid || !p.playerName) return '';
  const a = Array.from(p.playerName);
  return a.length > 10 ? a.slice(0, 10).join('') + '…' : p.playerName;
}

export function htmlEscape(v) {
  // 面板通过 innerHTML 构建列表，所有来自服务端/玩家名称的文本必须先转义。
  return String(v ?? '').replace(
    /[&<>"']/g,
    (ch) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[ch]
  );
}

export function labelText(p) {
  if (p.loot) {
    const n = lootName(p);
    const count = p.lootStack > 1 ? ` ×${p.lootStack}` : '';
    const d = Number.isFinite(p.distanceM) && p.distanceM >= 0 ? ` ${Math.round(p.distanceM)}m` : '';
    return `${n}${count}${d}`;
  }
  return p.playerNameValid && p.playerName ? String(p.playerName) : String(p.actor || '?');
}

export function countRelations(a) {
  // 未知 relation 仍按 player/object 归类，保证顶部统计总数与列表点位数一致。
  const o = { local: 0, teammate: 0, enemy: 0, player: 0, object: 0 };
  for (const p of a) o[p.relation in o ? p.relation : p.player ? 'player' : 'object']++;
  return o;
}
