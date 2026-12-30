#include "imguibase.h"
#include "../Function/Logger.h"
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")
#include "../Imgui/IMGUI/texture.h"
#include "../Imgui/IMGUI/font.h"
#include "../Menu/Menu.h"
#include "../Menu/MenuPages.h"
#include "../Function/Function.h"
#include "../Platform/Atk/AtkFeatureRuntime.h"
#include"../struct.h"
#include <chrono>
#include <thread>
#include <cstdio>

// ImguiBase 的运行逻辑集中在 ImGUI_Init：创建隐藏透明窗口与 D3D11 设备，
// 初始化字体/纹理，然后在本线程驱动 ImGui 帧循环；返回即通知 main 停线程。

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif


DWORD picker_flags = ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaPreview;
ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
ID3D11Device* g_pd3dDevice = nullptr;
ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
IDXGISwapChain* g_pSwapChain = nullptr;
ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;
UINT g_ResizeWidth = 0, g_ResizeHeight = 0;
std::vector<std::string> zdyfonts;
bool 模型文件存在 = false;


namespace font
{
   ImFont* calibri_bold = nullptr;
   ImFont* calibri_bold_hint = nullptr;
   ImFont* calibri_bold_hint2 = nullptr;
   std::vector<ImFont*> calibri_zdyfonts;
   ImFont* calibri_regular = nullptr;
   ImFont* icomoon_default = nullptr;
   ImFont* icomoon_menu = nullptr;
   ImFont* pixel_7_small = nullptr;
   ImFont* weapon_val = nullptr;
   ImFont* icomoon = nullptr;
   ImFont* DrawFont = nullptr;
}

namespace texture
{
    ID3D11ShaderResourceView* left_background = nullptr;
    ID3D11ShaderResourceView* modelbackground = nullptr;
    ID3D11ShaderResourceView* background = nullptr;
    ID3D11ShaderResourceView* logo = nullptr;
    ID3D11ShaderResourceView* arrow = nullptr;
    ID3D11ShaderResourceView* playermoder = nullptr;
    ID3D11ShaderResourceView* brimstoneimage = nullptr;
    ID3D11ShaderResourceView* item = nullptr;

    ID3D11ShaderResourceView* healthy_sp_l_hand = nullptr;
    ID3D11ShaderResourceView* healthy_sp_r_hand = nullptr;
    ID3D11ShaderResourceView* healthy_sp_head = nullptr;
    ID3D11ShaderResourceView* healthy_sp_upbody = nullptr;
    ID3D11ShaderResourceView* healthy_sp_dnbody = nullptr;
    ID3D11ShaderResourceView* healthy_sp_l_leg = nullptr;
    ID3D11ShaderResourceView* healthy_sp_r_leg = nullptr;
}

bool CreateRenderTarget()
{
    // 每次交换链重建后都要重新取得后台缓冲区并创建 RTV。
    ID3D11Texture2D* pBackBuffer = nullptr;
    if (FAILED(g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer)))) return false;
    const HRESULT result = g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
    return SUCCEEDED(result);
}

bool CreateDeviceD3D(HWND hWnd)
{
    // 优先硬件 D3D11；不支持时回退 WARP，随后基于当前窗口尺寸创建后台缓冲。
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED)
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res != S_OK)
        return false;

    return CreateRenderTarget();
}

void CleanupRenderTarget()
{
    // 先解绑输出合并阶段，再释放引用，避免交换链仍指向已销毁目标。
    if (g_pd3dDeviceContext) g_pd3dDeviceContext->OMSetRenderTargets(0, nullptr, nullptr);
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

void CleanupDeviceD3D()
{
    // 释放顺序固定为 RTV/纹理 -> 交换链 -> 上下文 -> 设备。
    CleanupRenderTarget();
    for (auto* view : { &texture::left_background, &texture::modelbackground, &texture::logo,
                        &texture::playermoder, &texture::brimstoneimage, &texture::item,
                        &texture::healthy_sp_l_hand, &texture::healthy_sp_r_hand, &texture::healthy_sp_head,
                        &texture::healthy_sp_upbody, &texture::healthy_sp_dnbody,
                        &texture::healthy_sp_l_leg, &texture::healthy_sp_r_leg }) {
        if (*view) (*view)->Release();
        *view = nullptr;
    }
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc_External(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    // 先让 ImGui Win32 后端处理输入；未消费的消息再走窗口生命周期分支。
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_CREATE:
    {
        MARGINS     Margin = { -1 };
        DwmExtendFrameIntoClientArea(hWnd, &Margin);
        break;
    }
    case WM_SIZE:
        if (g_pd3dDevice != NULL && wParam != SIZE_MINIMIZED)
        {
            // 只记录最新的宽高，在帧循环安全点统一重建交换链，避免连续 WM_SIZE 重入。
            g_ResizeWidth = LOWORD(lParam);
            g_ResizeHeight = HIWORD(lParam);
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case kAfgShowMenuMessage:
        ::ShowWindow(hWnd, SW_SHOW);
        ::SetWindowPos(hWnd, HWND_TOPMOST, 0, 0, 0, 0,
                       SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        开关.显示菜单 = true;
        return 0;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}

// 初始化覆盖窗口并运行整段渲染循环。函数返回时所有 D3D 资源与 ImGui 上下文均已释放。
void ImGUI_Init(int X, int Y)
{
    // 第一阶段建立无边框透明窗口；WDA_EXCLUDEFROMCAPTURE 失败只告警，不阻止运行。
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc_External, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, kAfgOverlayClassName, nullptr };
    ::RegisterClassExW(&wc);
    HWND hwnd = ::CreateWindowW(wc.lpszClassName, kAfgOverlayWindowTitle, WS_POPUP, 0, 0, X, Y, nullptr, nullptr, wc.hInstance, nullptr);
    if (!hwnd) {
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return;
    }
    atk_features::SetOverlayWindow(hwnd);
    if (!::SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE))
        LOG_WARN("绘制", "设置窗口防截屏属性失败，Win32 错误码=%lu。", ::GetLastError());
    if (!CreateDeviceD3D(hwnd))
    {
        atk_features::SetOverlayWindow(nullptr);
        CleanupDeviceD3D();
        ::DestroyWindow(hwnd);
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return;
    }

    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    // 初始使用分层且鼠标穿透的工具窗口；是否捕获鼠标会在每帧根据 ImGui 状态切换。
    LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    exStyle |= WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW;
    SetWindowLong(hwnd, GWL_EXSTYLE, exStyle);//鼠标穿透
    ShowWindow(hwnd, SW_HIDE);  // 隐藏窗口

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    ImFontConfig cfg;
    ImFontConfig cfg_regular;

    cfg.FontBuilderFlags = ImGuiFreeTypeBuilderFlags_ForceAutoHint | ImGuiFreeTypeBuilderFlags_LightHinting | ImGuiFreeTypeBuilderFlags_LoadColor | ImGuiFreeTypeBuilderFlags_Bitmap;
    cfg_regular.FontBuilderFlags = ImGuiFreeTypeBuilderFlags_ForceAutoHint | ImGuiFreeTypeBuilderFlags_LightHinting | ImGuiFreeTypeBuilderFlags_LoadColor;

    // font.h 中的字体数据是静态数组，禁止 ImGui 在销毁时释放它们
    cfg.FontDataOwnedByAtlas = false;

    font::calibri_bold = io.Fonts->AddFontFromFileTTF("c:/windows/fonts/msyh.ttc", 12.f, &cfg, io.Fonts->GetGlyphRangesChineseFull());
    font::calibri_bold_hint = io.Fonts->AddFontFromFileTTF("c:/windows/fonts/msyhbd.ttc", 16.f, &cfg, io.Fonts->GetGlyphRangesChineseFull());
    font::calibri_bold_hint2 = font::calibri_bold_hint;
    std::vector<const char*> fontFileNames;
    for (int i = 0; i < zdyfonts.size(); i++)
    {
        const std::string& font = zdyfonts[i];
        fontFileNames.push_back(font.c_str());
        ImFont* temp = io.Fonts->AddFontFromFileTTF(fontFileNames[i], 16.f, &cfg, io.Fonts->GetGlyphRangesChineseFull());
        font::calibri_zdyfonts.push_back(temp);
    }
    font::calibri_regular = io.Fonts->AddFontFromFileTTF("c:/windows/fonts/msyh.ttc", 16.f, &cfg_regular, io.Fonts->GetGlyphRangesChineseFull());
    font::icomoon_default = io.Fonts->AddFontFromMemoryTTF(icomoon_sizeof, sizeof(icomoon_sizeof), 35.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::icomoon_menu = io.Fonts->AddFontFromMemoryTTF(icomoon_sizeof, sizeof(icomoon_sizeof), 17.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::pixel_7_small = io.Fonts->AddFontFromMemoryTTF(pixel_7_small, sizeof(pixel_7_small), 10.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::icomoon = io.Fonts->AddFontFromMemoryTTF(icomoon, sizeof(icomoon), 20, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::weapon_val = io.Fonts->AddFontFromMemoryTTF(weapon_icon, sizeof(weapon_icon), 20, &cfg, io.Fonts->GetGlyphRangesCyrillic());

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);


    ImVec4 clear_color = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

    D3DX11_IMAGE_LOAD_INFO info{}; ID3DX11ThreadPump* pump{ nullptr };
    if (texture::left_background == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, left_background, sizeof(left_background), &info, pump, &texture::left_background, 0);
    if (texture::modelbackground == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, modelbackground, sizeof(modelbackground), &info, pump, &texture::modelbackground, 0);
    if (texture::logo == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, logo, sizeof(logo), &info, pump, &texture::logo, 0);
    if (texture::playermoder == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, playermoder_size, sizeof(playermoder_size), &info, pump, &texture::playermoder, 0);
    if (texture::brimstoneimage == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, brimstoneimage, sizeof(brimstoneimage), &info, pump, &texture::brimstoneimage, 0);
    if (texture::item == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, item, sizeof(item), &info, pump, &texture::item, 0);

    if (texture::healthy_sp_l_hand == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, healthy_sp_l_hand, sizeof(healthy_sp_l_hand), &info, pump, &texture::healthy_sp_l_hand, 0);
    if (texture::healthy_sp_r_hand == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, healthy_sp_r_hand, sizeof(healthy_sp_r_hand), &info, pump, &texture::healthy_sp_r_hand, 0);
    if (texture::healthy_sp_head == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, healthy_sp_head, sizeof(healthy_sp_head), &info, pump, &texture::healthy_sp_head, 0);
    if (texture::healthy_sp_upbody == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, healthy_sp_upbody, sizeof(healthy_sp_upbody), &info, pump, &texture::healthy_sp_upbody, 0);
    if (texture::healthy_sp_dnbody == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, healthy_sp_dnbody, sizeof(healthy_sp_dnbody), &info, pump, &texture::healthy_sp_dnbody, 0);
    if (texture::healthy_sp_l_leg == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, healthy_sp_l_leg, sizeof(healthy_sp_l_leg), &info, pump, &texture::healthy_sp_l_leg, 0);
    if (texture::healthy_sp_r_leg == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, healthy_sp_r_leg, sizeof(healthy_sp_r_leg), &info, pump, &texture::healthy_sp_r_leg, 0);
    初始化图片();
    ItemMap = initializeItem();

    // 置顶只设置一次（每帧 SetWindowPos/SWP_SHOWWINDOW 会持续触发 DWM 重排 → 拖累游戏帧）。
    ::SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, X, Y, SWP_SHOWWINDOW);
    int _prevClickThrough = -1;

    bool done = false;
    ::timeBeginPeriod(1);   // 提升系统定时器精度到1ms，否则 sleep_for 按 15.6ms 粒度 → 帧率被卡在~64
    while (!done)
    {
        // 每帧先排空 Win32 消息；WM_QUIT 会结束循环并进入统一清理路径。
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done) break;

        if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
        {
            CleanupRenderTarget();
            const HRESULT resized = g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_ResizeWidth = g_ResizeHeight = 0;
            if (FAILED(resized) || !CreateRenderTarget()) {
                LOG_ERROR("窗口", "重建渲染目标失败。");
                break;
            }
        }


        {
            // 鼠标坐标每帧更新；仅当 ImGui 是否捕获鼠标的状态变化时才改写窗口样式，
            // 避免菜单打开时也把点击穿透到游戏。
            POINT MousePos;
            GetCursorPos(&MousePos);
            ScreenToClient(hwnd, &MousePos);
            ImGui::GetIO().MousePos.x = static_cast<float>(MousePos.x);
            ImGui::GetIO().MousePos.y = static_cast<float>(MousePos.y);

            int _wantClickThrough = ImGui::GetIO().WantCaptureMouse ? 0 : 1;
            if (_wantClickThrough != _prevClickThrough)
            {
                LONG_PTR _es = ::GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
                _es |= static_cast<LONG_PTR>(WS_EX_LAYERED);
                if (_wantClickThrough) _es |= static_cast<LONG_PTR>(WS_EX_TRANSPARENT);
                else                   _es &= ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT);
                ::SetLastError(ERROR_SUCCESS);
                const LONG_PTR _previousStyle = ::SetWindowLongPtrW(hwnd, GWL_EXSTYLE, _es);
                const DWORD _styleError = _previousStyle == 0 ? ::GetLastError() : ERROR_SUCCESS;
                if (_styleError != ERROR_SUCCESS)
                    LOG_WARN("绘制", "设置窗口扩展样式失败，Win32 错误码=%lu。", _styleError);
                _prevClickThrough = _wantClickThrough;
            }
        }

        // 第三阶段构建并提交一帧：NewFrame -> Menu/Draw -> Render -> Present。
        auto _t0 = std::chrono::steady_clock::now();
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // 菜单与所有叠加层都在同一个 ImGui 帧中绘制。
        Menu();
        ImGui::EndFrame();
        ImGui::Render();

        const float clear_color_with_alpha[4] = { 0.0f, 0.0f, 0.0f, 0.0f }; //背景完全透明
        const float clear_color_with_alpha2[4] = { 0.0f, 0.0f, 0.0f, 1.0f }; //融合器黑色背景
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, 开关.融合器模式 ? clear_color_with_alpha2 : clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        auto _t1 = std::chrono::steady_clock::now();
        g_pSwapChain->Present(0, 0);
        auto _t2 = std::chrono::steady_clock::now();

        {
            static auto _fpsLast = std::chrono::steady_clock::now();
            static double _cpuSum = 0, _presSum = 0; static int _cnt = 0;
            _cpuSum += std::chrono::duration<double, std::milli>(_t1 - _t0).count();
            _presSum += std::chrono::duration<double, std::milli>(_t2 - _t1).count();
            _cnt++;
            auto _fpsNow = std::chrono::steady_clock::now();
            if (_fpsNow - _fpsLast >= std::chrono::milliseconds(1000)) {
                _fpsLast = _fpsNow;
                LOG_DEBUG("绘制性能",
                          "覆盖层帧率=%.1f 帧/秒 CPU耗时=%.2fms 呈现耗时=%.2fms。",
                          ImGui::GetIO().Framerate, _cpuSum/_cnt, _presSum/_cnt);
                _cpuSum = _presSum = 0; _cnt = 0;
            }
        }

        // 关闭垂直同步时按显示器刷新率限帧；先粗睡再短暂自旋，降低空转对游戏的 GPU 抢占。
        if (true)
        {
            static int _hz = 0;
            if (_hz <= 0) {
                DEVMODEW _dm{}; _dm.dmSize = sizeof(_dm); _hz = 0;
                for (DWORD _di = 0; _di < 8 && _hz <= 1; ++_di) {
                    DISPLAY_DEVICEW _dd{}; _dd.cb = sizeof(_dd);
                    if (!::EnumDisplayDevicesW(nullptr, _di, &_dd, 0)) break;
                    if ((_dd.StateFlags & (DISPLAY_DEVICE_ATTACHED_TO_DESKTOP | DISPLAY_DEVICE_PRIMARY_DEVICE)) == (DISPLAY_DEVICE_ATTACHED_TO_DESKTOP | DISPLAY_DEVICE_PRIMARY_DEVICE)) {
                        DEVMODEW _dm2{}; _dm2.dmSize = sizeof(_dm2);
                        if (::EnumDisplaySettingsW(_dd.DeviceName, ENUM_CURRENT_SETTINGS, &_dm2) && (int)_dm2.dmDisplayFrequency > 1) _hz = (int)_dm2.dmDisplayFrequency;
                    }
                }
                if (_hz <= 1 && ::EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &_dm) && (int)_dm.dmDisplayFrequency > 1) _hz = (int)_dm.dmDisplayFrequency;
                if (_hz <= 1) _hz = 60;
            }
            const auto _frameDur = std::chrono::duration<double>(1.0 / _hz);
            static auto _last = std::chrono::steady_clock::now();
            auto _el = std::chrono::steady_clock::now() - _last;
            if (_el < _frameDur) {
                auto _rem = _frameDur - _el;
                if (_rem > std::chrono::milliseconds(2))
                    std::this_thread::sleep_for(_rem - std::chrono::milliseconds(1));
                while (std::chrono::steady_clock::now() - _last < _frameDur) YieldProcessor();
            }
            _last = std::chrono::steady_clock::now();
        }
    }

    ::timeEndPeriod(1);
    // 先让菜单等待异步任务并释放其纹理，再按 ImGui 后端的逆序销毁上下文与 D3D。
    MenuPages::Shutdown();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    font::calibri_zdyfonts.clear();

    CleanupDeviceD3D();
    atk_features::SetOverlayWindow(nullptr);
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
}
