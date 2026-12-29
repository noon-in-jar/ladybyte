#include <ladybyte/application/splash.h>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <algorithm>

namespace ladybyte::application::detail {
  namespace {
    COLORREF color(graphics::Color c){return RGB(c.red,c.green,c.blue);}
    std::wstring wide(std::string_view value) {
      const auto count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),int(value.size()),nullptr,0);
      if(!count)return L"";
      std::wstring result(count,L'\0');
      MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),int(value.size()),result.data(),count);
      return result;
    }

    class WinSplash final : public NativeStartupSurface {
      HWND window_{}, label_{}, progress_{};
      HBRUSH background_{};
      COLORREF foreground_{};
      std::vector<std::uint32_t> pixels_;
      int imageWidth_{},imageHeight_{};
      bool unknown_=true;
      static constexpr wchar_t name_[]=L"Ladybyte.NativeStartup";
      static LRESULT CALLBACK procedure(HWND window,UINT message,WPARAM w,LPARAM l) {
        auto* self=reinterpret_cast<WinSplash*>(GetWindowLongPtrW(window,GWLP_USERDATA));
        if(message==WM_NCCREATE) {
          self=static_cast<WinSplash*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
          SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        if(!self)return DefWindowProcW(window,message,w,l);
        switch(message) {
          case WM_PAINT: {
            PAINTSTRUCT paint{};auto dc=BeginPaint(window,&paint);
            RECT area{};GetClientRect(window,&area);FillRect(dc,&area,self->background_);
            if(!self->pixels_.empty()) {
              const auto scale=std::min(160.0/self->imageWidth_,160.0/self->imageHeight_);
              const int width=std::max(1,int(self->imageWidth_*scale));
              const int height=std::max(1,int(self->imageHeight_*scale));
              BITMAPINFO bitmap{};
              bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
              bitmap.bmiHeader.biWidth=self->imageWidth_;bitmap.bmiHeader.biHeight=-self->imageHeight_;
              bitmap.bmiHeader.biPlanes=1;bitmap.bmiHeader.biBitCount=32;bitmap.bmiHeader.biCompression=BI_RGB;
              SetStretchBltMode(dc,HALFTONE);
              StretchDIBits(dc,(area.right-width)/2,36+(160-height)/2,width,height,0,0,
                self->imageWidth_,self->imageHeight_,self->pixels_.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
            }
            EndPaint(window,&paint);return 0;
          }
          case WM_CTLCOLORSTATIC:
            SetTextColor(reinterpret_cast<HDC>(w),self->foreground_);
            SetBkMode(reinterpret_cast<HDC>(w),TRANSPARENT);
            return reinterpret_cast<LRESULT>(self->background_);
          case WM_CLOSE: ShowWindow(window,SW_HIDE);return 0;
          case WM_NCDESTROY: self->window_=nullptr;SetWindowLongPtrW(window,GWLP_USERDATA,0);break;
        }
        return DefWindowProcW(window,message,w,l);
      }
      void paint() {
        if(!window_)return;
        MSG message{};
        // Only this startup window and its native children are dispatched.
        for(int i=0;i<32&&PeekMessageW(&message,window_,0,0,PM_REMOVE);++i) {
          if(message.message==WM_QUIT){PostQuitMessage(int(message.wParam));break;}
          TranslateMessage(&message);DispatchMessageW(&message);
        }
        UpdateWindow(window_);
      }
    public:
      explicit WinSplash(const SplashOptions& options) {
        if(!options.image.empty()) {
          auto image=graphics::decodePng(std::as_bytes(options.image));
          if(!image)throw std::runtime_error(image.error());
          imageWidth_=(*image)->size().width;imageHeight_=(*image)->size().height;
          for(auto pixel:(*image)->pixels()) {
            const unsigned inverse=255-(pixel>>24);
            const auto composite=[&](unsigned channel,unsigned background){return std::min(255u,channel+(background*inverse+127)/255);};
            pixels_.push_back((composite((pixel>>16)&255,options.background.red)<<16)|
              (composite((pixel>>8)&255,options.background.green)<<8)|composite(pixel&255,options.background.blue));
          }
        }
        foreground_=color(options.foreground);background_=CreateSolidBrush(color(options.background));
        if(!background_)return;
        INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_PROGRESS_CLASS};
        InitCommonControlsEx(&controls);
        WNDCLASSEXW cls{};cls.cbSize=sizeof(cls);cls.hInstance=GetModuleHandleW(nullptr);
        cls.lpfnWndProc=procedure;cls.lpszClassName=name_;cls.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
        if(!RegisterClassExW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
        RECT screen{};SystemParametersInfoW(SPI_GETWORKAREA,0,&screen,0);
        const int width=440,height=300;
        window_=CreateWindowExW(WS_EX_TOOLWINDOW,name_,L"Loading",WS_POPUP|WS_BORDER,
          screen.left+(screen.right-screen.left-width)/2,screen.top+(screen.bottom-screen.top-height)/2,
          width,height,nullptr,nullptr,cls.hInstance,this);
        if(!window_)return;
        if(options.progress) {
          progress_=CreateWindowExW(0,PROGRESS_CLASSW,nullptr,WS_CHILD|WS_VISIBLE|PBS_MARQUEE,
            100,214,240,16,window_,nullptr,cls.hInstance,nullptr);
          if(progress_) {
            SendMessageW(progress_,PBM_SETRANGE32,0,10000);
            SendMessageW(progress_,PBM_SETMARQUEE,TRUE,30);
          }
        }
        label_=CreateWindowExW(0,L"STATIC",L"Loading…",WS_CHILD|WS_VISIBLE|SS_CENTER,
          20,244,400,32,window_,nullptr,cls.hInstance,nullptr);
        if(label_)SendMessageW(label_,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
        ShowWindow(window_,SW_SHOWNOACTIVATE);paint();
      }
      ~WinSplash() override {
        if(window_)DestroyWindow(window_);
        if(background_)DeleteObject(background_);
      }
      bool ready(bool progress) const {return window_&&label_&&(!progress||progress_); }
      void report(const startup::Update& value) override {
        if(!window_)return;
        if(label_&&!value.message.empty())SetWindowTextW(label_,wide(value.message).c_str());
        if(progress_) {
          if(unknown_!=!value.fraction) {
            unknown_=!value.fraction;
            SendMessageW(progress_,PBM_SETMARQUEE,FALSE,0);
            auto style=GetWindowLongPtrW(progress_,GWL_STYLE);
            SetWindowLongPtrW(progress_,GWL_STYLE,unknown_?style|PBS_MARQUEE:style&~PBS_MARQUEE);
            if(unknown_)SendMessageW(progress_,PBM_SETMARQUEE,TRUE,30);
          }
          if(value.fraction)SendMessageW(progress_,PBM_SETPOS,WPARAM(*value.fraction*10000),0);
        }
        paint();
      }
    };
  }
  std::unique_ptr<NativeStartupSurface> platformStartupSurface(const SplashOptions& options) {
    auto result=std::make_unique<WinSplash>(options);
    if(!result->ready(options.progress))return {};
    return result;
  }
}
