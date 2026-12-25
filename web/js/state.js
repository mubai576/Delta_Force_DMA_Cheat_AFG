// 共享可变状态模块：所有模块通过同一个 app 对象读写运行时状态，
// 避免散落的全局变量，并方便测试时重置/注入。
import { MAPS } from './constants.js';

export const app = {
  state: null,
  lastSeq: -1,
  mapImg: null,
  drag: null,
  isPaused: false,
  activeMap: MAPS.daba,
  activeMapKey: 'daba',
  activePanel: null,
  camera: { u: 0.5, v: 0.5 },
  coordCache: new Map(),
  smoothPos: new Map(),
  smoothRaf: 0,
  smoothLast: 0
};
