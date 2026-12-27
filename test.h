// Optional visual and timing checks. Only included in builds with -Tests.
struct Probe {
    FILE* log{};
    int step=0;
    bool down=false;
    double initial=-1,previous=0;
    double cpu=0;
    std::vector<double> intervals;
    bool measured=false;
    int failures=0;
    Probe(){
        fopen_s(&log,"probe.txt","w");
        if(!log)throw E_FAIL;
    }
    void check(bool valid,const char* message){
        fprintf(log,"%s  %s\n",valid?"OK":"FAIL",message);
        if(!valid)++failures;
        fflush(log);
    }
    ~Probe(){fprintf(log,"Failures: %d\n",failures);fclose(log);}
    static double used(){
        FILETIME a,b,c,d;GetProcessTimes(GetCurrentProcess(),&a,&b,&c,&d);
        return (c.dwLowDateTime+double(d.dwLowDateTime)+4294967296.*(c.dwHighDateTime+d.dwHighDateTime))/1e7;
    }
    void shot(Graphics& g,const char* name){
        ComPtr<ID3D11Texture2D> back,copy;
        require(g.chain->GetBuffer(0,IID_PPV_ARGS(&back)));
        D3D11_TEXTURE2D_DESC desc;back->GetDesc(&desc);
        desc.BindFlags=desc.MiscFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        require(g.device->CreateTexture2D(&desc,nullptr,&copy));
        g.context->CopyResource(copy.Get(),back.Get());
        D3D11_MAPPED_SUBRESOURCE map{};
        require(g.context->Map(copy.Get(),0,D3D11_MAP_READ,0,&map));
        BITMAPINFOHEADER h{};h.biSize=sizeof(h);h.biWidth=g.width;h.biHeight=-int(g.height);h.biPlanes=1;h.biBitCount=32;
        BITMAPFILEHEADER f{};f.bfType=0x4d42;f.bfOffBits=sizeof(f)+sizeof(h);f.bfSize=f.bfOffBits+4*g.width*g.height;
        FILE* file{};fopen_s(&file,name,"wb");if(!file)throw E_FAIL;
        fwrite(&f,sizeof(f),1,file);fwrite(&h,sizeof(h),1,file);
        for(unsigned i=0;i<g.height;i++)fwrite(static_cast<BYTE*>(map.pData)+map.RowPitch*i,4*g.width,1,file);
        fclose(file);g.context->Unmap(copy.Get(),0);
    }
    void input(double now,Interface& u,HWND wnd){
        struct Click {double when;float x,y;};
        constexpr Click steps[]={{7.95,415,428},{8.48,674,533},{9.52,674,533},{9.91,717,30},
            {10.46,380,507},{10.79,790,424},{11.03,786,425},{11.33,774,368},{11.83,710,437},
            {12.25,698,530},{16.48,703,529},{16.85,718,30},{17.3,375,425},{17.6,375,467}};
        auto& io=ImGui::GetIO();
        if(step<int(std::size(steps))&&now>=steps[step].when){
            io.AddMousePosEvent(steps[step].x*u.scale,steps[step].y*u.scale);
            io.AddMouseButtonEvent(0,!down);
            if(down)step++;
            down=!down;
        }else io.AddMousePosEvent(420*u.scale,285*u.scale);
        if(now>19.2)PostMessage(wnd,WM_CLOSE,0,0);
    }
    int phase=0;
    bool minimized=false;
    static inline bool confirmed=false;
    static void CALLBACK restore(HWND hwnd,UINT,UINT_PTR id,DWORD){
        confirmed=IsIconic(hwnd);
        KillTimer(hwnd,id);
        ShowWindow(hwnd,SW_RESTORE);
    }
    void observe(double now,Interface& u,HWND wnd,Graphics& g){
        bool top=(GetWindowLongPtrW(wnd,GWL_EXSTYLE)&WS_EX_TOPMOST)!=0;
        if(!phase&&now>.15){
            check(top,"Topmost on launch");phase++;
            RECT box;GetWindowRect(wnd,&box);
            MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(wnd,MONITOR_DEFAULTTONEAREST),&mi);
            auto m=mi.rcMonitor;
            check(abs(box.left+box.right-m.left-m.right)<=1&&abs(box.top+box.bottom-m.top-m.bottom)<=1,"Centered");
            fprintf(log,"Adapter: %ls, resolution %u x %u\n",g.adapter.Description,g.width,g.height);
        }
        if(phase==1&&now>1){
            check(!top,"End of launch pin");shot(g,"start.bmp");phase++;
        }
        if(now>1.5&&!measured){
            if(initial<0){initial=now;cpu=used();}
            else intervals.push_back((now-previous)*1000);
            previous=now;
            if(now-initial>=6){
                measured=true;std::sort(intervals.begin(),intervals.end());
                fprintf(log,"%.3f s  %zu frames  %.2f FPS  median %.2f ms  p95 %.2f ms  CPU %.3f s\n",
                   now-initial,intervals.size(),intervals.size()/(now-initial),intervals[intervals.size()/2],
                   intervals[size_t(intervals.size()*.95)],used()-cpu);
                fflush(log);
            }
        }
        if(phase==2&&now>9.2){check(u.selected==1&&u.state==State::Running,"Lunar and progress");shot(g,"loading.bmp");phase++;}
        if(phase==3&&now>10.33){check(u.state==State::Ready&&u.settings,"Cancel + settings");shot(g,"settings.bmp");phase++;}
        if(phase==4&&now>10.96){check(u.options[2]&&u.options[3]&&top,"Banner and pin");phase++;}
        if(phase==5&&now>16.2){check(!top&&u.selected==2&&u.state==State::Done,"Unpin + Eclipse done");shot(g,"done.bmp");phase++;}
        if(phase==6&&now>16.59&&!minimized){
            minimized=true;
            SetTimer(wnd,1,130,&restore);
            PostMessageW(wnd,WM_SYSCOMMAND,SC_MINIMIZE,0);
        }
        if(phase==6&&now>17.85){
            check(confirmed&&!IsIconic(wnd),"Rendering resumed after minimize");
            check(!u.options[0]&&!u.options[1]&&u.state==State::Ready,"Reset, motion off and parallax off");phase++;
        }
        if(phase==7&&now>18.9&&u.animating){check(false,"Idle timeout");phase++;PostMessage(wnd,WM_CLOSE,0,0);}
        if(now>17.85 && !u.animating){check(!u.animating,"No continuous rendering at rest");PostMessage(wnd,WM_CLOSE,0,0);}
    }
};



