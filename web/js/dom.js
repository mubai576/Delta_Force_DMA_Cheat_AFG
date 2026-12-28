// DOM 引用模块：获取画布/2D 上下文，并把配置面板控件 ID 映射为对象 c。
// 必须在 DOM 解析后加载（入口为 type="module" 自动延迟）。
import { DEFAULTS } from './constants.js';

export const $ = (id) => document.getElementById(id);
export const canvas = $('radar');
export const ctx = canvas.getContext('2d');

// 配置面板控件必须与 DEFAULTS 同 ID；映射后的对象允许 logic/ui 直接读取当前值。
export const ids = Object.keys(DEFAULTS);
export const c = Object.fromEntries(ids.map((x) => [x, $(x)]));
// localStorage 只保存显示偏好，房间号和访问令牌不会写入持久化配置。
export const cfgKey = 'sjz-multimap-radar-v1';
