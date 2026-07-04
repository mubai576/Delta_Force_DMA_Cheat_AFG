#pragma once
#define IMGUI_DEFINE_MATH_OPERATORS

#include "../Imgui/IMGUI/imgui_impl_dx11.h"
#include "../Imgui/IMGUI/imgui_impl_win32.h"
#include "../Imgui/IMGUI/imgui_internal.h"
#include "../Imgui/IMGUI/imgui_freetype.h"

#include <d3d11.h>
#include <tchar.h>

#include "../Imgui/IMGUI/notify.h"

#include <D3DX11tex.h>
#pragma comment(lib, "D3DX11.lib")
#include "../Imgui/image/image.h"
#include <algorithm>
#include <Uxtheme.h>
#include <dwmapi.h> 
#include <string>
#include <vector>
#include <WinUser.h>
#include "../struct.h"


extern DWORD picker_flags;
extern ImGuiWindowFlags window_flags;
extern ID3D11Device* g_pd3dDevice;
extern ID3D11DeviceContext* g_pd3dDeviceContext;
extern IDXGISwapChain* g_pSwapChain;
extern ID3D11RenderTargetView* g_mainRenderTargetView;
extern std::vector<std::string> zdyfonts;
extern bool 模型文件存在;

void ImGUI_Init(int X, int Y);

namespace font
{
    extern ImFont* calibri_bold ;
    extern ImFont* calibri_bold_hint ;
    extern ImFont* calibri_bold_hint2 ;
    extern std::vector<ImFont*> calibri_zdyfonts;
    extern ImFont* calibri_regular ;
    extern ImFont* icomoon_default ;
    extern ImFont* icomoon_menu ;
    extern ImFont* pixel_7_small ;
    extern ImFont* weapon_val ;
    extern ImFont* icomoon ;
    extern ImFont* DrawFont ;
}

namespace texture
{
    extern ID3D11ShaderResourceView* left_background ;
    extern ID3D11ShaderResourceView* modelbackground ;
    extern ID3D11ShaderResourceView* background ;
    extern ID3D11ShaderResourceView* logo ;
    extern ID3D11ShaderResourceView* arrow ;
    extern ID3D11ShaderResourceView* playermoder ;
    extern ID3D11ShaderResourceView* brimstoneimage ;
    extern ID3D11ShaderResourceView* item ;

    extern ID3D11ShaderResourceView* healthy_sp_l_hand ;
    extern ID3D11ShaderResourceView* healthy_sp_r_hand ;
    extern ID3D11ShaderResourceView* healthy_sp_head ;
    extern ID3D11ShaderResourceView* healthy_sp_upbody ;
    extern ID3D11ShaderResourceView* healthy_sp_dnbody ;
    extern ID3D11ShaderResourceView* healthy_sp_l_leg ;
    extern ID3D11ShaderResourceView* healthy_sp_r_leg ;
}
