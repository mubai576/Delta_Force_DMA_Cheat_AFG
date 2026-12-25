// DOM 引用模块：获取画布/2D 上下文，并把配置面板控件 ID 映射为对象 c。
// 必须在 DOM 解析后加载（入口为 type="module" 自动延迟）。
import { DEFAULTS } from './constants.js';

export const $ = (id) => document.getElementById(id);
export const canvas = $('radar');
export const ctx = canvas.getContext('2d');

export const ids = Object.keys(DEFAULTS);
export const c = Object.fromEntries(ids.map((x) => [x, $(x)]));
export const cfgKey = 'sjz-multimap-radar-v1';
