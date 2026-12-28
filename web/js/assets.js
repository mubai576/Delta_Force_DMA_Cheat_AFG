// 资源与物品信息模块：加载 items/items_quality/heroes JSON，维护头像图片缓存，
// 并提供品质/价格/干员/耐久/装备文本等查询函数。
// 调用关系：ui.js boot() -> loadAssets()；render/panels/logic -> 本模块查询函数；
// 资源加载或头像就绪后通过 setAssetsChanged() 注册的回调触发重绘。
import { qualityColors, levelColors } from './constants.js';

let itemNames = Object.create(null);
let itemQualities = Object.create(null);
let heroNames = Object.create(null);
const avatarImages = new Map();
let assetsChanged = () => {};

// 注册资源变更回调（由 ui.js boot() 设置为 renderHighLoot + draw）。
export function setAssetsChanged(fn) {
  assetsChanged = fn;
}

// 并发加载物品名/品质/干员表；失败时回退为空对象，不阻塞页面。
export function loadAssets() {
  return Promise.all([
    fetch('/items.json')
      .then((r) => (r.ok ? r.json() : {}))
      .catch(() => ({})),
    fetch('/items_quality.json')
      .then((r) => (r.ok ? r.json() : {}))
      .catch(() => ({})),
    fetch('/heroes.json')
      .then((r) => (r.ok ? r.json() : {}))
      .catch(() => ({}))
  ]).then(([n, q, h]) => {
    itemNames = n || {};
    itemQualities = q || {};
    heroNames = h || {};
    assetsChanged();
  });
}

export function lootQuality(p) {
  // 优先使用服务端已解析品质，缺失时再查询物品表。
  const bq = Number(p.lootQuality);
  if (bq >= 1 && bq <= 6) return Math.trunc(bq);
  const q = Number(itemQualities[String(p.lootId || '')]) || 0;
  return q >= 1 && q <= 6 ? q : 0;
}

export function lootUnitPrice(p) {
  if (p.lootPriceValid === false) return 0;
  const lp = Number(p.lootPrice);
  if (Number.isFinite(lp) && lp > 0) return lp;
  const pp = Number(p.price);
  return Number.isFinite(pp) && pp > 0 ? pp : 0;
}

export function lootTotalPrice(p) {
  // 单价有效时才乘以堆叠数量；无效价格保持 0，避免侧栏把未知物品排到首位。
  const unit = lootUnitPrice(p);
  return unit > 0 ? unit * Math.max(1, Number(p.lootStack) || 1) : 0;
}

export function formatPrice(val) {
  const n = Number(val);
  if (!Number.isFinite(n) || n <= 0) return '--';
  if (n < 10000) return Math.round(n).toLocaleString('zh-CN');
  if (n < 1000000) {
    const w = n / 10000;
    return (n % 10000 === 0 ? w.toFixed(0) : w.toFixed(1)) + '万';
  }
  return (n / 10000).toFixed(0) + '万';
}

export function playerKills(p) {
  // killsValid=false 是明确“未知”，与真实 0 杀区分；兼容旧字段 killCount。
  if (p.killsValid === false) return { valid: false, count: null };
  if (p.killsValid && Number.isFinite(Number(p.kills))) {
    return { valid: true, count: Math.max(0, Math.trunc(Number(p.kills))) };
  }
  if (Number.isFinite(Number(p.kills)) && p.kills !== null && p.kills !== undefined) {
    return { valid: true, count: Math.max(0, Math.trunc(Number(p.kills))) };
  }
  if (Number.isFinite(Number(p.killCount)) && p.killCount !== null && p.killCount !== undefined) {
    return { valid: true, count: Math.max(0, Math.trunc(Number(p.killCount))) };
  }
  return { valid: false, count: null };
}

export function lootName(p) {
  return p.lootName || itemNames[String(p.lootId || '')] || p.lootId || (p.lootContainer ? '物资容器' : '未知物资');
}

export function weaponName(p) {
  const id = String(p.weaponId || '');
  return p.weaponName || itemNames[id] || (id ? `ID ${id}` : p.weaponIdentity ? `ID ${p.weaponIdentity}` : 'unknown');
}

export function levelColor(level) {
  const n = Number(level);
  return n >= 1 && n <= 6 ? levelColors[n] : levelColors[0];
}

export function weaponQuality(p) {
  const q = Number(itemQualities[String(p.weaponId || '')]) || 0;
  return q >= 1 && q <= 6 ? q : 0;
}

export function weaponColor(p) {
  const q = weaponQuality(p);
  return q ? qualityColors[q] : '#d9edf8';
}

export function helmetDurability(p) {
  const has = p.helmetValid && p.maxHelmet > 0;
  return { t: String(has ? Math.max(0, Math.round(p.helmet)) : 0), c: has ? levelColor(p.helmetLevel) : '#7b8f9c' };
}

export function armorDurability(p) {
  const has = p.armorValid && p.maxArmor > 0;
  return { t: String(has ? Math.max(0, Math.round(p.armor)) : 0), c: has ? levelColor(p.armorLevel) : '#7b8f9c' };
}

export function weaponLabel(p) {
  if (!p.weaponValid || !(p.weaponId || p.weaponIdentity)) return null;
  return { t: weaponName(p), c: weaponColor(p) };
}

export function equipmentText(p) {
  if (!p.equipmentValid) return 'unknown';
  const a = [];
  if (p.chestLevel) a.push(`胸挂 ${p.chestLevel}级`);
  if (p.bagLevel) a.push(`背包 ${p.bagLevel}级`);
  return a.join(' / ') || 'none';
}

export function heroName(p) {
  return p.heroName || heroNames[String(p.heroId || '')] || '未知干员';
}

export function avatarFor(p) {
  // 每个干员只创建一次 Image；加载失败会缓存失败状态，避免每帧反复请求坏地址。
  if (!p.player || !p.heroId) return null;
  const id = String(p.heroId);
  let rec = avatarImages.get(id);
  if (!rec) {
    const img = new Image();
    rec = { img, ready: false, failed: false };
    avatarImages.set(id, rec);
    img.onload = () => {
      rec.ready = true;
      assetsChanged();
    };
    img.onerror = () => {
      rec.failed = true;
      assetsChanged();
    };
    img.src = '/avatars/' + id + '.png?v=1';
  }
  return rec.ready ? rec.img : null;
}
