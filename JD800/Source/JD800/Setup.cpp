#include <string>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <filesystem>
namespace fs=std::filesystem;
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    wchar_t exe[32768]{};
    if(!GetModuleFileNameW(nullptr,exe,32768))return 1;
    PWSTR local=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local)))return 1;
    fs::path folder=fs::path(local)/L"Programs"/L"Common"/L"VST3";CoTaskMemFree(local);
    auto dst=folder/L"Roland JD-800.vst3";
    auto src=fs::path(exe).parent_path()/L"Roland JD-800.vst3";
    auto show=[](const wchar_t* t){MessageBoxW(nullptr,t,L"JD-800",MB_OK);};
    std::error_code ec;
    if(!fs::is_regular_file(src/L"Contents"/L"x86_64-win"/L"Roland JD-800.vst3",ec)){
        show(L"Extract the entire ZIP, then run Setup alongside the Roland JD-800.vst3 folder.");return 2;
    }
    if(fs::exists(dst,ec)){show(L"A JD-800.vst3 folder already exists at this location. Move it aside first if you wish to install this version.");return 2;}
    auto message=L"Install the JD-800 instrument for this user in\n\n"+dst.wstring()+L" ?";
    if(MessageBoxW(nullptr,message.c_str(),L"JD-800 Setup",MB_OKCANCEL)!=IDOK)return 0;
    fs::create_directories(folder,ec);
    auto stage=folder/(L"JD800-install-"+std::to_wstring(GetCurrentProcessId()));
    if(ec||!fs::create_directory(stage,ec)){show(L"Could not create installation folder.");return 3;}
    fs::copy(src,stage,fs::copy_options::recursive,ec);
    if(!ec)fs::rename(stage,dst,ec);
    if(ec){std::error_code cleanup;fs::remove_all(stage,cleanup);show(L"Installation failed. The plug-in can also be copied manually.");return 4;}
    show(L"Installed. Rescan instruments in your DAW. Add the displayed VST3 location to the scanner if needed.");return 0;
}

