#include <windows.h>
#include <windowsx.h>
#include <wrl/client.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <dcomp.h>
#include <wincodec.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
#include "ui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

using Microsoft::WRL::ComPtr;
using Clock = std::chrono::steady_clock;
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
namespace {
void require(HRESULT hr) { if(FAILED(hr)) throw hr; }
struct WaitHandle {
    HANDLE value{};
    ~WaitHandle(){ if(value) CloseHandle(value); }
};
struct Graphics {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain2> chain;
    ComPtr<ID3D11RenderTargetView> target;
    ComPtr<IDCompositionDevice> compositor;
    ComPtr<IDCompositionTarget> surface;
    ComPtr<IDCompositionVisual> visual;
    ComPtr<IDCompositionEffectGroup> effect;
    ComPtr<IWICImagingFactory> factory;
    std::array<ComPtr<ID3D11ShaderResourceView>,5> images;
    WaitHandle ready;
    DXGI_ADAPTER_DESC adapter{};
    UINT width{},height{};

    void resize(UINT w,UINT h){
        if(!w||!h||(w==width && h==height)) return;
        context->OMSetRenderTargets(0,nullptr,nullptr);
        target.Reset();
        if(width) require(chain->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT));
        width=w;height=h;
        ComPtr<ID3D11Texture2D> buffer;
        require(chain->GetBuffer(0,IID_PPV_ARGS(&buffer)));
        require(device->CreateRenderTargetView(buffer.Get(),nullptr,&target));
    }
    void opacity(float value){
        require(effect->SetOpacity(value));
        require(compositor->Commit());
    }
    void init(HWND hwnd,UINT w,UINT h){
        auto create=[&](D3D_DRIVER_TYPE type){
            return D3D11CreateDevice(nullptr,type,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,
              D3D11_SDK_VERSION,&device,nullptr,&context);
        };
        if(FAILED(create(D3D_DRIVER_TYPE_HARDWARE))) require(create(D3D_DRIVER_TYPE_WARP));
        ComPtr<IDXGIDevice> dx; require(device.As(&dx));
        ComPtr<IDXGIAdapter> gpu; require(dx->GetAdapter(&gpu)); require(gpu->GetDesc(&adapter));
        ComPtr<IDXGIFactory2> manager; require(gpu->GetParent(IID_PPV_ARGS(&manager)));
        DXGI_SWAP_CHAIN_DESC1 d{};
        d.Width=w;d.Height=h;d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc.Count=1;
        d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;d.BufferCount=3;
        d.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        d.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED;
        d.Scaling=DXGI_SCALING_STRETCH;
        d.Flags=DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
        ComPtr<IDXGISwapChain1> base;
        require(manager->CreateSwapChainForComposition(device.Get(),&d,nullptr,&base));
        require(base.As(&chain));
        require(chain->SetMaximumFrameLatency(2));
        ready.value=chain->GetFrameLatencyWaitableObject();
        if(!ready.value) throw E_FAIL;
        resize(w,h);
        require(DCompositionCreateDevice(dx.Get(),IID_PPV_ARGS(&compositor)));
        require(compositor->CreateTargetForHwnd(hwnd,TRUE,&surface));
        require(compositor->CreateVisual(&visual));
        require(compositor->CreateEffectGroup(&effect));
        require(visual->SetContent(chain.Get()));
        require(visual->SetEffect(effect.Get()));
        require(surface->SetRoot(visual.Get()));
        opacity(0);
        require(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
    }
    void textures(Interface& ui){
        for(int i=0;i<5;i++){
            UINT w=256,h=256;
            std::vector<unsigned char> data;
            if(i<4){
                HRSRC res=FindResourceW(nullptr,MAKEINTRESOURCEW(101+i),RT_RCDATA);
                if(!res) throw E_FAIL;
                auto bytes=static_cast<BYTE*>(LockResource(LoadResource(nullptr,res)));
                if(!bytes) throw E_FAIL;
                ComPtr<IWICStream> stream;require(factory->CreateStream(&stream));
                require(stream->InitializeFromMemory(bytes,SizeofResource(nullptr,res)));
                ComPtr<IWICBitmapDecoder> decoder;
                require(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&decoder));
                ComPtr<IWICBitmapFrameDecode> frame; require(decoder->GetFrame(0,&frame));
                ComPtr<IWICFormatConverter> convert; require(factory->CreateFormatConverter(&convert));
                require(convert->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
                require(convert->GetSize(&w,&h));
                data.resize(w*h*4);
                require(convert->CopyPixels(nullptr,w*4,UINT(data.size()),data.data()));
                // Straight-alpha mipmaps need colour beyond the transparent ridge line.
                if(i<2){
                    for(UINT y=h-1;y>0;--y){
                        auto row=data.data()+y*w*4, above=row-w*4;
                        for(UINT x=0;x<w*4;x+=4)if(!above[x+3]){
                            above[x]=row[x];above[x+1]=row[x+1];above[x+2]=row[x+2];
                        }
                    }
                }
            }else data.assign(w*h*4,255);
            // Recreate the two radial opacity masks and the lunar vignette once, at upload.
            if(i>=2)for(UINT y=0;y<h;y++)for(UINT x=0;x<w;x++){
                float sx=(float(x)/w-.5f)/(i==2?.5f:i==3?.36f:.57f);
                float sy=(float(y)/h-.5f)/(i==2?.405f:i==3?.4f:.83f);
                float r=sqrtf(sx*sx+sy*sy);
                float a=i==4?(r-.26f)/.74f:(1-r)/.32f;
                data[(y*w+x)*4+3]=BYTE(std::clamp(a,0.f,1.f)*255);
            }
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width=w;desc.Height=h;desc.ArraySize=1;desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.SampleDesc.Count=1;desc.Usage=D3D11_USAGE_DEFAULT;
            desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
            desc.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
            ComPtr<ID3D11Texture2D> image;
            require(device->CreateTexture2D(&desc,nullptr,&image));
            context->UpdateSubresource(image.Get(),0,nullptr,data.data(),w*4,0);
            require(device->CreateShaderResourceView(image.Get(),nullptr,&images[i]));
            context->GenerateMips(images[i].Get());
            ui.texture[i]=reinterpret_cast<ImTextureID>(images[i].Get());
        }
    }
};
float scale=1;
int winW=840,winH=570;
void metrics(HMONITOR monitor,UINT dpi,RECT& box){
    MONITORINFO info{sizeof(info)};GetMonitorInfoW(monitor,&info);
    RECT work=info.rcWork;
    scale=std::min({dpi/96.f,(work.right-work.left-16)/840.f,(work.bottom-work.top-16)/570.f});
    winW=int(roundf(scale*840));winH=int(roundf(scale*570));
    box.left=std::clamp((info.rcMonitor.left+info.rcMonitor.right-winW)/2,work.left,work.right-winW);
    box.top=std::clamp((info.rcMonitor.top+info.rcMonitor.bottom-winH)/2,work.top,work.bottom-winH);
    box.right=box.left+winW;box.bottom=box.top+winH;
}
LRESULT CALLBACK procedure(HWND wnd,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_LBUTTONDOWN){
        float x=GET_X_LPARAM(l)/scale,y=GET_Y_LPARAM(l)/scale;
        if(y<330 && !(x>=690 && y<=60)){
            SendMessageW(wnd,WM_NCLBUTTONDOWN,HTCAPTION,GetMessagePos());
            return 0;
        }
    }
    if(ImGui_ImplWin32_WndProcHandler(wnd,msg,w,l))return 1;
    switch(msg){
        case WM_DPICHANGED:{
            RECT r=*reinterpret_cast<RECT*>(l), tmp;
            metrics(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST),LOWORD(w),tmp);
            SetWindowPos(wnd,nullptr,r.left,r.top,winW,winH,SWP_NOZORDER|SWP_NOACTIVATE);
            return 0;
        }
        case WM_NCHITTEST:return HTCLIENT;
        case WM_SYSCOMMAND: if((w&0xfff0)==SC_KEYMENU || (w&0xfff0)==SC_MAXIMIZE)return 0;break;
        case WM_ERASEBKGND:return 1;
        case WM_CLOSE:DestroyWindow(wnd);return 0;
        case WM_DESTROY:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(wnd,msg,w,l);
}
#ifdef NOX_TEST
#include "test.h"
#endif
int run(HINSTANCE instance){
    ImGui_ImplWin32_EnableDpiAwareness();
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc=procedure;wc.hInstance=instance;wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.lpszClassName=L"N0X.ImGui.Window";
    if(!RegisterClassExW(&wc))throw HRESULT_FROM_WIN32(GetLastError());
    POINT cursor{};GetCursorPos(&cursor);
    auto monitor=MonitorFromPoint(cursor,MONITOR_DEFAULTTOPRIMARY);
    RECT box{};metrics(monitor,UINT(96*ImGui_ImplWin32_GetDpiScaleForMonitor(monitor)),box);
    HWND wnd=CreateWindowExW(WS_EX_APPWINDOW|WS_EX_NOREDIRECTIONBITMAP|WS_EX_TOPMOST,
        wc.lpszClassName,L"N0X_loader",WS_POPUP|WS_MINIMIZEBOX|WS_SYSMENU,box.left,box.top,
        winW,winH,nullptr,nullptr,instance,nullptr);
    if(!wnd)throw HRESULT_FROM_WIN32(GetLastError());
    Graphics gfx;gfx.init(wnd,winW,winH);
    IMGUI_CHECKVERSION();ImGui::CreateContext();
    auto& io=ImGui::GetIO();io.IniFilename=io.LogFilename=nullptr;
    io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
    if(!ImGui_ImplWin32_Init(wnd)||!ImGui_ImplDX11_Init(gfx.device.Get(),gfx.context.Get()))throw E_FAIL;
    Interface ui;ui.init();gfx.textures(ui);
    bool running=true,first=true,fading=true,asleep=false,dirty=true,frameReady=false;
    auto origin=Clock::now(),last=origin;
    auto pin=[&](bool on){SetWindowPos(wnd,on?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,
          SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);};
    #ifdef NOX_TEST
    Probe probe;
    #endif
    while(running){
        // Wait for DXGI instead of spinning. Minimized and static windows sleep until input.
        bool pause=IsIconic(wnd)||(!first&&!fading&&!ui.animating&&!dirty);
        DWORD wait=(!pause && frameReady)?WAIT_OBJECT_0:MsgWaitForMultipleObjectsEx(pause?0:1,&gfx.ready.value,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(wait==WAIT_FAILED)throw HRESULT_FROM_WIN32(GetLastError());
        if(!pause&&wait==WAIT_OBJECT_0)frameReady=true;
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT){running=false;break;}
            TranslateMessage(&msg);DispatchMessageW(&msg);dirty=true;
        }
        if(!running)break;
        if(IsIconic(wnd)){asleep=true;continue;}
        if(pause||!frameReady)continue;
        frameReady=false;
        dirty=false;
        gfx.resize(winW,winH);ui.scale=scale;
        auto stamp=Clock::now();
        double now=std::chrono::duration<double>(stamp-origin).count();
        float dt=std::chrono::duration<float>(stamp-last).count();last=stamp;
        if(asleep||first)dt=.008f;
        asleep=false;
        ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();
        #ifdef NOX_TEST
        probe.input(now,ui,wnd);
        #endif
        ImGui::NewFrame();
        Action action=ui.frame(now,std::min(dt,.05f));
        ImGui::Render();
        if(action==Action::Close){DestroyWindow(wnd);break;}
        if(action==Action::Pin)pin(ui.options[3]||fading);
        gfx.context->OMSetRenderTargets(1,gfx.target.GetAddressOf(),nullptr);
        const float clear[]={.8941f,.8863f,.8667f,1};
        gfx.context->ClearRenderTargetView(gfx.target.Get(),clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        #ifdef NOX_TEST
        probe.observe(now,ui,wnd,gfx);
        #endif
        require(gfx.chain->Present(1,0));
        if(first){
            first=false;
            ShowWindow(wnd,SW_SHOWNORMAL);
            SetForegroundWindow(wnd);
            origin=last=Clock::now();
        }else if(fading){
            float f=std::min(1.f,float(now/.47));
            gfx.opacity(f*f*(3-2*f));
            if(f>=1){fading=false;pin(ui.options[3]);}
        }
        if(action==Action::Minimize)ShowWindow(wnd,SW_MINIMIZE);
    }
    ImGui_ImplDX11_Shutdown();ImGui_ImplWin32_Shutdown();ImGui::DestroyContext();
    if(IsWindow(wnd))DestroyWindow(wnd);
    UnregisterClassW(wc.lpszClassName,instance);
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int){
    const auto hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int result=1;
    try{require(hr);result=run(instance);}
    catch(HRESULT code){
        wchar_t message[128];swprintf_s(message,L"Unable to start the interface. Error code 0x%08X",unsigned(code));
        MessageBoxW(nullptr,message,L"N0X_loader",MB_OK|MB_ICONERROR);
    }
    if(SUCCEEDED(hr))CoUninitialize();
    return result;
}


