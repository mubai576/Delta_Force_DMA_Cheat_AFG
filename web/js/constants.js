// 常量与地图配置模块：集中放置颜色表、地图参数、界面默认值和缓存时长。
// 被 dom/assets/logic/render/ui 模块引用，不依赖其他业务模块。
// 高价值物资侧栏最多保留的条目数。
export const HIGH_LOOT_LIMIT = 7;

// 物资品质色（0=未知，1~6 对应品质）与玩家护甲等级色分开定义。
export const qualityColors = ['#8a9aa5', '#d9edf8', '#66d17a', '#4db7ff', '#bd7dff', '#ffd15c', '#ff5d73'];
export const levelColors = ['#7f95a3', '#ffffff', '#66d17a', '#4db7ff', '#bd7dff', '#ffd15c', '#ff5d73'];
export const TEAM_COLORS = [
  '#45d6ff',
  '#ff9f43',
  '#b47cff',
  '#2ee6a6',
  '#ff6b9d',
  '#ffd166',
  '#7f9cff',
  '#ff7f6b',
  '#8de06a',
  '#e879f9'
];

// 每张地图保存底图、世界坐标原点/跨度、旋转方向与区域校准参数；
// worldToUV() 依赖这些参数把服务端世界坐标映射到当前底图。
export const MAPS = {
  daba: {
    key: 'daba',
    name: '零号大坝',
    image: '/maps/daba.jpg',
    originX: 357426.3,
    originY: -769916.0,
    centerX: 358155.6875,
    centerY: 750191.75,
    width: 81086.304688,
    height: 80988.5,
    rotate: 0,
    sheetW: 250,
    sheetH: 180,
    shiftU: 0.0302528,
    shiftV: -0.0784115,
    regions: [
      { name: '行政辖区', x: 364598.8125, y: -787795.0 },
      { name: '军营', x: 336667.7813, y: -793117.8125 },
      { name: '水泥厂', x: 336179.1875, y: -776354.5625 },
      { name: '主变电站', x: 371413.0625, y: -768131.25 },
      { name: '游客中心', x: 392334.9063, y: -750165.75 },
      { name: '管道区域', x: 325340.7188, y: -795599.5 }
    ]
  },
  cgxg: {
    key: 'cgxg',
    name: '长弓溪谷',
    image: '/maps/cgxg.jpg',
    originX: 405944.3,
    originY: -654007,
    centerX: 330551.75,
    centerY: 639913.875,
    width: 112800,
    height: 112800,
    rotate: 90,
    sheetW: 250,
    sheetH: 250,
    regions: []
  },
  htjd: {
    key: 'htjd',
    name: '航天基地',
    image: '/maps/htjd.jpg',
    originX: 668761,
    originY: -452739,
    centerX: 669337,
    centerY: 446449.75,
    width: 65442.871094,
    height: 65442.871094,
    rotate: 0,
    sheetW: 250,
    sheetH: 250,
    regions: []
  },
  bks: {
    key: 'bks',
    name: '巴克什',
    image: '/maps/bks.jpg',
    originX: 378659,
    originY: -448791,
    centerX: 380000,
    centerY: 456000,
    width: 60000,
    height: 60000,
    rotate: 0,
    sheetW: 250,
    sheetH: 230,
    regions: []
  },
  cxjy: {
    key: 'cxjy',
    name: '潮汐监狱',
    image: '/maps/cxjy.jpg',
    originX: 53232,
    originY: -51924,
    centerX: 50383.464844,
    centerY: 51155.902344,
    width: 36596.421875,
    height: 36596.421875,
    rotate: 0,
    sheetW: 250,
    sheetH: 230,
    regions: []
  },
  az3: {
    key: 'az3',
    name: 'AZ3核电站',
    image: '/maps/az3.jpg',
    originX: 213221,
    originY: -199347,
    centerX: 197518.90625,
    centerY: 204814.046875,
    width: 80999.179688,
    height: 80831.398438,
    rotate: -90,
    sheetW: 250,
    sheetH: 230,
    regions: []
  },
  unknown: {
    key: 'unknown',
    name: '未知地图',
    image: '',
    originX: 0,
    originY: 0,
    centerX: 0,
    centerY: 0,
    width: 100000,
    height: 100000,
    rotate: 0,
    sheetW: 256,
    sheetH: 256,
    regions: []
  }
};

export function resolveMap(key, name) {
  // 优先使用服务端稳定 key 和已知别名；缺失或未知时再从本地化名称推断，
  // 最终回退到 unknown，渲染层会改用坐标网格而不是错误套用其他地图。
  const mapAliases = {
    map_db: 'daba',
    map_yc: 'cgxg',
    map_bks: 'bks',
    map_htjd: 'htjd',
    map_cxjy: 'cxjy',
    map_az3: 'az3'
  };
  const resolvedKey = mapAliases[key] || key;
  if (resolvedKey && MAPS[resolvedKey]) return MAPS[resolvedKey];
  const n = String(name || '')
    .toUpperCase()
    .replace(/[^A-Z0-9]/g, '');
  if (n.includes('DAMIRIS')) return MAPS.daba;
  if (n.includes('FORREST') || n.includes('FOREST')) return MAPS.cgxg;
  if (n.includes('BRAKKESH')) return MAPS.bks;
  if (n.includes('SPACECENTER')) return MAPS.htjd;
  if (n.includes('TIDE')) return MAPS.cxjy;
  if (n.includes('AZ3') || n.includes('AZ5')) return MAPS.az3;
  return MAPS.unknown;
}

// UE 世界 yaw -> 当前地图 canvas 朝向角（度）。世界坐标经 MAPS.rotate 旋转后，
// 朝向箭头必须叠加同一个地图旋转角才能与底图方向一致。
export function headingCanvasDeg(yawDeg, mapRotate) {
  const yaw = Number(yawDeg);
  if (!Number.isFinite(yaw)) return 0;
  return yaw + (Number(mapRotate) || 0);
}

// 控件默认值同时决定 dom.js 中需要绑定的控件 ID；新增配置项必须同步修改 HTML。
export const DEFAULTS = {
  mapOpacity: '0.9',
  zoom: '2.2',
  followLocal: true,
  showDead: true,
  showFog: true,
  showHeading: true,
  showGear: true,
  markerSize: '16',
  loot: true,
  containers: true,
  lootLabels: true,
  hideEmptyContainers: true,
  minLootQuality: '0',
  minLootPrice: '0',
  outliers: false,
  labels: true,
  refreshRate: '15',
  positionLimit: '100000',
  osdShowStatus: true,
  osdShowHighLoot: true,
  osdShowTelemetry: true,
  osdShowLegend: false,
  osdShowDiag: false,
  osdOpacity: '0.85'
};

// 坐标缓存清理 TTL：仅用于清理已从 state 中消失的玩家缓存，迷雾玩家保留最后有效坐标。
export const POSITION_CACHE_MS = 30000;
