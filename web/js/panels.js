// 侧栏列表面板模块：渲染“高价值物资”列表与“队伍”分组面板。
// 调用关系：ui.js updateUI()/saveCfg()/资源加载回调 -> renderHighLoot()/renderTeams()；
// 本模块只生成 DOM 片段，不直接绘制地图。
import { HIGH_LOOT_LIMIT } from './constants.js';
import { $ } from './dom.js';
import { app } from './state.js';
import {
  lootTotalPrice,
  lootQuality,
  formatPrice,
  playerKills,
  lootName,
  heroName,
  helmetDurability,
  armorDurability,
  weaponLabel,
  equipmentText
} from './assets.js';
import {
  teamColor,
  color,
  htmlEscape,
  shortName,
  isIncapacitated,
  nearestRegion,
  rawPoints,
  relationVisible,
  healthColor
} from './logic.js';

// 按价格/品质/距离排序生成高价值物资列表（最多 HIGH_LOOT_LIMIT 条）；
// 调用方：ui.js updateUI()/saveCfg() 与资源加载回调。
export function renderHighLoot() {
  const listEl = $('highLootList');
  const countBadge = $('highLootCount');
  if (!listEl) return;
  const matched = rawPoints().filter((p) => {
    if (!p.loot || !relationVisible(p)) return false;
    if (p.lootContainer && lootTotalPrice(p) <= 0) return false;
    return true;
  });
  matched.sort((a, b) => {
    const dp = lootTotalPrice(b) - lootTotalPrice(a);
    if (dp !== 0) return dp;
    const dq = lootQuality(b) - lootQuality(a);
    if (dq !== 0) return dq;
    const da = Number.isFinite(a.distanceM) && a.distanceM >= 0 ? a.distanceM : Infinity;
    const db = Number.isFinite(b.distanceM) && b.distanceM >= 0 ? b.distanceM : Infinity;
    return da - db;
  });
  const top = matched.slice(0, HIGH_LOOT_LIMIT);
  if (countBadge) countBadge.textContent = String(top.length);
  if (!top.length) {
    listEl.innerHTML = '<span class="team-empty">暂无符合条件的物资</span>';
    return;
  }
  listEl.innerHTML = top
    .map((p) => {
      const col = color(p);
      const stack = p.lootStack > 1 ? ` ×${p.lootStack}` : '';
      const name = `${lootName(p)}${stack}`;
      const price = formatPrice(lootTotalPrice(p));
      const actor = htmlEscape(String(p.actor || ''));
      return `<button type="button" class="hl-row" data-actor="${actor}" title="${htmlEscape(name)} · ${price}"><span class="hl-main"><span class="hl-dot" style="background:${col}"></span><span class="hl-name" style="color:${col}">${htmlEscape(name)}</span></span><span class="hl-price">${price}</span></button>`;
    })
    .join('');
}

// 按 TeamId 分组生成队伍卡片（己方优先、存活统计、装备/血量/位置）；
// 调用方：ui.js updateUI()。
export function renderTeams(points) {
  const box = $('teamsList');
  const btnCount = $('teamsBtnCount');
  const meta = $('teamsPanelMeta');
  if (!box) return;
  const groups = new Map();
  let totalPlayers = 0;
  let alivePlayers = 0;
  let deadPlayers = 0;

  for (const p of points) {
    if (!p.player) continue;
    totalPlayers++;
    if (isIncapacitated(p)) deadPlayers++;
    else alivePlayers++;
    const id = Number(p.teamId) || 0;
    let g = groups.get(id);
    if (!g) {
      g = { id, players: [], own: false };
      groups.set(id, g);
    }
    if (p.relation === 'local' || p.relation === 'teammate') g.own = true;
    g.players.push(p);
  }

  if (btnCount) btnCount.textContent = String(groups.size);
  if (meta) {
    meta.textContent = groups.size
      ? `${groups.size} 队 · ${totalPlayers} 人 · 存活 ${alivePlayers} / 阵亡 ${deadPlayers}`
      : '暂无玩家';
  }
  if (!groups.size) {
    box.innerHTML = '<span class="team-empty">暂无玩家</span>';
    return;
  }

  const lt = Number(app.state?.localTeam) || 0;
  const arr = [...groups.values()].sort(
    (a, b) => (b.id === lt) - (a.id === lt) || (a.own === b.own ? (a.id || 999999) - (b.id || 999999) : a.own ? -1 : 1)
  );

  box.innerHTML = arr
    .map((g) => {
      const rel = g.own ? '己方' : g.id > 0 ? '敌方' : '未知';
      const teamTitle = g.id > 0 ? `${rel} · 队伍 ${g.id}` : '未知阵营';
      const gAlive = g.players.filter((p) => !isIncapacitated(p)).length;
      const gKills = g.players.reduce((s, p) => {
        const k = playerKills(p);
        return s + (k.valid ? k.count : 0);
      }, 0);
      const hasKills = g.players.some((p) => playerKills(p).valid);
      g.players.sort(
        (a, b) =>
          (b.local ? 1 : 0) - (a.local ? 1 : 0) ||
          (isIncapacitated(a) ? 1 : 0) - (isIncapacitated(b) ? 1 : 0) ||
          String(a.playerName || '').localeCompare(String(b.playerName || ''), 'zh-CN')
      );

      const cardsHtml = g.players
        .map((p) => {
          const dead = isIncapacitated(p);
          const border = color(p);
          const pName = p.playerNameValid && p.playerName ? p.playerName : String(p.actor || '?');
          const hero = heroName(p);
          const fallbackChar = Array.from(shortName(p) || hero || '?')[0] || '?';
          const avatarHtml = p.heroId
            ? `<img src="/avatars/${encodeURIComponent(String(p.heroId))}.png?v=1" alt="" onerror="this.remove()">`
            : htmlEscape(fallbackChar);
          const k = playerKills(p);
          const tags = [];
          if (p.local) tags.push('<span class="p-tag local">本人</span>');
          if (dead) tags.push('<span class="p-tag dead">阵亡</span>');
          if (p._fog) tags.push('<span class="p-tag fog">迷雾</span>');
          tags.push(
            k.valid
              ? `<span class="p-tag kills">击杀 ${k.count}</span>`
              : '<span class="p-tag kills pending">击杀 --</span>'
          );

          const hp = p.vitalsValid ? `${Math.max(0, p.health).toFixed(0)}/${p.maxHealth.toFixed(0)}` : '--';
          const helm = helmetDurability(p);
          const arm = armorDurability(p);
          const weapon = weaponLabel(p);
          const equip = equipmentText(p);
          const specParts = [
            `<span style="color:${healthColor(p)}">HP ${hp}</span>`,
            `<span>头 <b style="color:${helm.c}">${helm.t}</b></span>`,
            `<span>甲 <b style="color:${arm.c}">${arm.t}</b></span>`
          ];
          if (weapon) specParts.push(`<span style="color:${weapon.c}">${htmlEscape(weapon.t)}</span>`);
          if (p.equipmentValid && equip !== 'none') specParts.push(`<span>${htmlEscape(equip)}</span>`);

          const region = nearestRegion(p) || '未知区域';
          const dist = Number.isFinite(p.distanceM) && p.distanceM >= 0 ? `${p.distanceM.toFixed(0)}m` : '--';
          const actor = htmlEscape(String(p.actor || ''));

          return `<div class="player-card${dead ? ' is-dead' : ''}" data-actor="${actor}">
        <span class="player-avatar" style="border-color:${border}">${avatarHtml}</span>
        <div class="player-info">
          <div class="player-top">
            <span class="player-name" title="${htmlEscape(pName)}">${htmlEscape(pName)}</span>
            <span class="player-hero">${htmlEscape(hero)}</span>
            <span class="player-tags">${tags.join('')}</span>
          </div>
          <div class="player-specs">${specParts.join('')}</div>
          <div class="player-loc"><span>${htmlEscape(region)}</span><span>${dist}</span></div>
        </div>
      </div>`;
        })
        .join('');

      return `<div class="team-group">
      <div class="team-group-head">
        <span class="team-swatch" style="background:${teamColor(g.id)}"></span>
        <span class="team-group-title">${teamTitle}</span>
        <span class="team-group-stats">存活 ${gAlive}/${g.players.length}${hasKills ? ` · 击杀 ${gKills}` : ''}</span>
      </div>
      ${cardsHtml}
    </div>`;
    })
    .join('');
}
