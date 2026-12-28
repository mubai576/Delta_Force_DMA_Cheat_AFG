// 网页雷达入口模块（ES Module）。
// 拆分后的职责：constants(常量/地图) -> dom(节点) -> state(共享状态) -> assets(资源)
// -> logic(派生数据) -> render(画布) -> panels(侧栏) -> ui(交互/轮询) -> 本文件启动。
import { boot } from './js/ui.js';

// 入口只负责启动；状态轮询、资源加载、画布绘制和事件绑定均由 ui.js 组织。
boot();
