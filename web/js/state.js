// 共享可变状态模块：所有模块通过同一个 app 对象读写运行时状态，
// 避免散落的全局变量，并方便测试时重置/注入。
import { MAPS } from './constants.js';

export const app = {
  // state/lastSeq 是服务端最新快照和去重序号；isPaused 仅冻结 UI 更新，不停止网络轮询。
  state: null,
  lastSeq: -1,
  mapImg: null,
  drag: null,
  isPaused: false,
  // 当前地图和相机中心使用归一化 UV；真实坐标换算由 logic.js 完成。
  activeMap: MAPS.daba,
  activeMapKey: 'daba',
  activePanel: null,
  camera: { u: 0.5, v: 0.5 },
  // positionCache 保存迷雾时的最后有效位置，smoothPos 仅用于玩家标记的绘制插值。
  positionCache: new Map(),
  smoothPos: new Map(),
  smoothRaf: 0,
  smoothLast: 0
};
