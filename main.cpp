#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <Xinput.h>
#include <filesystem>
#include <Mod/CppUserModBase.hpp>
#include <DynamicOutput/DynamicOutput.hpp>
#include <UE4SSRuntime.hpp>
#include <Unreal/Hooks/Hooks.hpp>
#include <Unreal/UObjectGlobals.hpp>
#include <Unreal/UObject.hpp>
#include <Unreal/CoreUObject/UObject/Class.hpp>
#include <Unreal/UEngine.hpp>
#include <Unreal/CoreUObject/UObject/UnrealType.hpp>
#include <Unreal/Core/Containers/Array.hpp>
#include "motion.hpp"
#include "music.hpp"
#include <Unreal/AGameModeBase.hpp>

extern "C" IMAGE_DOS_HEADER __ImageBase;
using namespace RC;
using namespace RC::Unreal;
namespace {
std::filesystem::path modFolder() {
    wchar_t file[32768]{};
    GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase),file,32768);
    return std::filesystem::path(file).parent_path().parent_path();
}
Settings readSettings() {
    auto ini=modFolder()/L"config.ini";
    Settings s;
    auto read=[&](const wchar_t* key,auto& out,float low=0,float high=1) {
        wchar_t value[64]{};
        if(!GetPrivateProfileStringW(L"DynamicTitleScreen",key,L"",value,64,ini.c_str())) return;
        if constexpr(std::is_same_v<decltype(out),bool&>) {
            if(!_wcsicmp(value,L"true") || !wcscmp(value,L"1")) out=true;
            if(!_wcsicmp(value,L"false") || !wcscmp(value,L"0")) out=false;
        } else {
            wchar_t* end{};
            float v=wcstof(value,&end);
            if(end!=value && !*end && std::isfinite(v)) out=std::clamp(v,low,high);
        }
    };
    read(L"Enabled",s.enabled);
    read(L"QuietTitle",s.quietTitle);
    read(L"MouseParallax",s.mouse);
    read(L"Controller",s.controller);
    read(L"IdleDrift",s.drift);
    read(L"EntranceAnimation",s.entrance);
    read(L"ParallaxStrength",s.strength,0,.1f);
    read(L"SmoothingSpeed",s.speed,.1f,30);
    read(L"BaseZoom",s.zoom,1,1.3f);
    read(L"BreathingZoom",s.breathing,0,.1f);
    read(L"BreathingSpeed",s.frequency,0,3);
    read(L"IdleDriftStrength",s.amplitude,0,.05f);
    read(L"EntranceDuration",s.duration,.1f,30);
    return s;
}
UObject* child(UObject* obj,const wchar_t* name) {
    auto field=obj?obj->GetValuePtrByPropertyNameInChain<UObject*>(name):nullptr;
    return field?*field:nullptr;
}
class DynamicTitleScreen final : public CppUserModBase {
    Settings settings{};
    TitleAudio audio{};
    std::filesystem::path cache=modFolder()/L"audio.ini";
    Hook::GlobalCallbackId initHook{}, travelHook{};
    UObject* category{};
    UFunction *volumeFn{}, *setVolumeFn{};
    struct VolumeArgs { FString name; float value{}; };
    static_assert(sizeof(FString)==16);

    static bool query(UObject* obj,const wchar_t* name) {
        auto fn=obj?obj->GetFunctionByNameInChain(name):nullptr;
        bool value{};
        if(fn) obj->ProcessEvent(fn,&value);
        return value;
    }
    static bool profileLevels(UEngine* engine, Levels& levels) {
        auto supervisor=child(child(engine,L"GameSingleton"),L"m_save_game_supervisor");
        auto save=child(supervisor,L"m_save_game");
        if(!save) return false;
        auto common=CastField<FStructProperty>(save->GetPropertyByNameInChain(L"m_common_chunk"));
        auto type=common ? common->GetStruct().Get() : nullptr;
        auto options=type ? CastField<FStructProperty>(type->FindProperty(FName(L"game_option_setting",FNAME_Find))) : nullptr;
        auto layout=options ? options->GetStruct().Get() : nullptr;
        if(!layout) return false;
        auto bgm=CastField<FFloatProperty>(layout->FindProperty(FName(L"bgm_volume",FNAME_Find)));
        auto se=CastField<FFloatProperty>(layout->FindProperty(FName(L"se_volume",FNAME_Find)));
        if(!bgm || !se) return false;
        auto data=options->ContainerPtrToValuePtr<void>(common->ContainerPtrToValuePtr<void>(save));
        levels={*bgm->ContainerPtrToValuePtr<float>(data),*se->ContainerPtrToValuePtr<float>(data)};
        return levels.valid();
    }
    // Steam 1.9.0 only. Check both the entry jump and its destination before
    // using the supervisor's unreflected task and state fields.
    using RequestLoad = void(*)(UObject*, bool);
    static RequestLoad nativeLoader() {
        auto base=reinterpret_cast<const unsigned char*>(GetModuleHandleW(nullptr));
        auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        auto nt=reinterpret_cast<const IMAGE_NT_HEADERS*>(base+dos->e_lfanew);
        if(nt->FileHeader.TimeDateStamp!=0x5e0517a6 || nt->OptionalHeader.SizeOfImage!=0xfa65000 ||
           memcmp(base+0x53f280,"\xe9\x8b\x3c\x00\x06",5) ||
           memcmp(base+0x6542f10,"\x48\x89\x5c\x24\x08\x57\x48\x83\xec\x20\x48\x83\xb9\xb0\x04\x00\x00\x00",18))
            return nullptr;
        return reinterpret_cast<RequestLoad>(uintptr_t(base)+0x53f280);
    }
    bool attempted{}, loading{};
    void preload(UEngine* engine,UObject* actor) {
        if(!audio.applying || audio.seen || (attempted && !loading)) return;
        if(!actor || actor->GetClassPrivate()->GetName()!=L"BP_AdvertiseState_C") {
            if(loading && actor) loading=false;
            return;
        }
        auto request=nativeLoader();
        if(!request) { attempted=true; return; }
        auto sup=child(child(engine,L"GameSingleton"),L"m_save_game_supervisor");
        if(!sup || sup->GetClassPrivate()->GetName()!=L"VGSaveGameSupervisor" ||
           !child(sup,L"m_world_context") || !child(sup,L"m_save_game")) return;
        auto raw=reinterpret_cast<const unsigned char*>(sup);
        if(*reinterpret_cast<const uintptr_t*>(raw+0x4b0) ||
           *reinterpret_cast<const unsigned*>(raw+0x48)!=3) return;
        Levels levels;
        if(!profileLevels(engine,levels)) return;
        if(!attempted) {
            attempted=true;
            if(!levels.matches({1,1})) return;
            request(sup,true);
            loading=true;
            return;
        }
        loading=false;
        if(!audio.acceptEarly(levels)) return;
        apply(L"MainBGM",levels.bgm);
        apply(L"MainSE",levels.se);
        Output::send<LogLevel::Normal>(STR("[DynamicTitleScreen] Early profile BGM {}, SE {}. Mixer {}/{}.\n"),
            levels.bgm,levels.se,volume(L"MainBGM"),volume(L"MainSE"));
    }
    bool reportProfile{};
    void loadAudio() {
        wchar_t value[96]{};
        GetPrivateProfileStringW(L"Title",L"Levels",L"",value,96,cache.c_str());
        Levels levels;
        if(swscanf_s(value,L"%f %f",&levels.bgm,&levels.se)==2 && levels.valid())
            audio.saved=levels;
    }
    void saveAudio() {
        auto value=std::to_wstring(audio.saved.bgm)+L" "+std::to_wstring(audio.saved.se);
        if(!WritePrivateProfileStringW(L"Title",L"Levels",value.c_str(),cache.c_str()))
            Output::send<LogLevel::Warning>(STR("[DynamicTitleScreen] Cannot write audio.ini.\n"));
    }
    float volume(const wchar_t* name) {
        VolumeArgs args{FString(name)};
        category->ProcessEvent(volumeFn,&args);
        return args.value;
    }
    void apply(const wchar_t* name,float target,bool force=false) {
        if(!force && std::abs(volume(name)-target)<.0001f) return;
        VolumeArgs args{FString(name),target};
        category->ProcessEvent(setVolumeFn,&args);
    }
    void initAudio(AGameModeBase* mode) {
        bool title=mode && mode->GetFullName().find(L"/Game/Product/Map/Title/LV_Title.")!=StringType::npos;
        if(audio.tracking || audio.pending.valid()) attempted=true;
        loading=false;
        audio.enter(title);
        if(title) reportProfile=true;
        if(!title) return;
        category=UObjectGlobals::StaticFindObject<UObject*>(nullptr,nullptr,STR("/Script/CriWareRuntime.Default__AtomCategory"));
        if(!category || !(volumeFn=category->GetFunctionByNameInChain(L"GetVolumeByName")) ||
           !(setVolumeFn=category->GetFunctionByNameInChain(L"SetVolumeByName"))) {
            audio.enter(false);
            Output::send<LogLevel::Warning>(STR("[DynamicTitleScreen] QuietTitle unavailable.\n"));
            return;
        }
        apply(L"MainBGM",audio.target.bgm,true);
        apply(L"MainSE",audio.target.se,true);
        Output::send<LogLevel::Normal>(STR("[DynamicTitleScreen] QuietTitle applied BGM {}, SE {}.\n"),audio.target.bgm,audio.target.se);
    }
    void updateAudio(UEngine* engine,UObject* title, ULONGLONG now) {
        if(audio.applying) {
            bool visible=query(title,L"IsInViewport");
            bool prompt=visible && query(child(title,L"PressStart"),L"IsVisible");
            audio.observeMenu(now,prompt,visible && query(child(title,L"Menu"),L"IsVisible"));
            if(audio.applying && (prompt || !audio.seen)) {
                apply(L"MainBGM",audio.target.bgm);
                apply(L"MainSE",audio.target.se);
                return;
            }
        }
        bool protect=audio.applying || audio.waiting;
        if(!protect && now<audio.nextSample) return;
        Levels live{-1,-1};
        if(!profileLevels(engine,live)) live={-1,-1};
        if(protect) audio.transition(live);
        if(audio.sample(now,live)) saveAudio();
        if(protect) {
            apply(L"MainBGM",audio.target.bgm);
            apply(L"MainSE",audio.target.se);
        }
        if(audio.tracking && !audio.waiting && live.valid() && reportProfile) {
            Output::send<LogLevel::Normal>(STR("[DynamicTitleScreen] Profile BGM {}, SE {}. Mixer {}/{}.\n"),
                live.bgm,live.se,volume(L"MainBGM"),volume(L"MainSE"));
            reportProfile=false;
        }
    }
    Motion motion{};
    Hook::GlobalCallbackId hook{};
    UObject* library{};
    uintptr_t active{};
    ULONGLONG nextCheck{},nextPad{};
    Point input(UEngine* engine,Point size) {
        DWORD pid{};
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        if(pid!=GetCurrentProcessId()) return {};
        if(settings.controller && GetTickCount64()>=nextPad) {
            XINPUT_STATE pad{};
            if(XInputGetState(0,&pad)==ERROR_SUCCESS) {
                auto axis=[](int v) {
                    constexpr int dead=XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE;
                    return std::copysign(std::clamp((std::abs(v)-dead)/float(32767-dead),0.f,1.f),float(v));
                };
                Point p{axis(pad.Gamepad.sThumbRX),-axis(pad.Gamepad.sThumbRY)};
                if(p.x || p.y) return p;
            } else nextPad=GetTickCount64()+2000;
        }
        if(!settings.mouse) return {};
        auto instance=child(engine,L"GameInstance");
        if(!instance) return {};
        auto players=instance->GetValuePtrByPropertyNameInChain<TArray<UObject*>>(L"LocalPlayers");
        if(!players || !players->Num() || !players->GetData()) return {};
        auto pc=child((*players)[0],L"PlayerController");
        auto fn=pc?pc->GetFunctionByNameInChain(L"GetMousePosition"):nullptr;
        if(!fn) return {};
        struct { float x,y; bool valid; } mouse{};
        pc->ProcessEvent(fn,&mouse);
        if(!mouse.valid || mouse.x<0 || mouse.y<0 || mouse.x>size.x || mouse.y>size.y) return {};
        return {2*mouse.x/size.x-1,2*mouse.y/size.y-1};
    }
    void update(UEngine* engine,float dt) {
        auto now=GetTickCount64();
        if((!audio.applying && !audio.waiting && now<nextCheck) || !engine || !std::isfinite(dt)) return;
        auto client=child(engine,L"GameViewport");
        auto mode=child(child(client,L"World"),L"AuthorityGameMode");
        auto actor=child(mode,L"m_state_actor");
        preload(engine,actor);
        auto title=child(actor,L"m_title_widget");
        if(audio.applying || audio.tracking) updateAudio(engine,title,now);
        if(now<nextCheck) return;
        auto bg=title && title->GetClassPrivate()->GetName()==L"WBP_TitleWidget_C"?child(title,L"bg"):nullptr;
        if(!bg || bg->GetClassPrivate()->GetName()!=L"Image") {
            active=0;
            nextCheck=now+200;
            return;
        }
        auto sizeFn=library->GetFunctionByNameInChain(L"GetViewportSize");
        auto dpiFn=library->GetFunctionByNameInChain(L"GetViewportScale");
        auto set=bg->GetFunctionByNameInChain(L"SetRenderTransform");
        if(!sizeFn || !dpiFn || !set) return;
        struct { UObject* context; Point size; } pixels{client};
        struct { UObject* context; float value; } dpi{client};
        library->ProcessEvent(sizeFn,&pixels);
        library->ProcessEvent(dpiFn,&dpi);
        if(!(pixels.size.x>1 && pixels.size.y>1 && dpi.value>0)) return;
        // Reacquire the widget every tick. Only retain an identity for entrance timing.
        if(active!=reinterpret_cast<uintptr_t>(bg)) {
            active=reinterpret_cast<uintptr_t>(bg);
            motion={};
            Output::send<LogLevel::Normal>(STR("[DynamicTitleScreen] Animating WBP_TitleWidget.bg.\n"));
        }
        auto transform=motion.step(settings,dt,input(engine,pixels.size),
            {pixels.size.x/dpi.value,pixels.size.y/dpi.value});
        bg->ProcessEvent(set,&transform);
    }
public:
    DynamicTitleScreen(){ ModName=STR("DynamicTitleScreen"); ModVersion=STR("1.2.1"); }
    ~DynamicTitleScreen() override {
        if(travelHook) Hook::UnregisterCallback(travelHook);
        if(initHook) Hook::UnregisterCallback(initHook);
        if(hook) Hook::UnregisterCallback(hook);
    }
    void on_unreal_init() override {
        settings=readSettings();
        if(!settings.enabled) return;
        if(settings.quietTitle) loadAudio();
        library=UObjectGlobals::StaticFindObject<UObject*>(nullptr,nullptr,STR("/Script/UMG.Default__WidgetLayoutLibrary"));
        if(library && UE4SSRuntime::IsEngineTickAvailable())
            hook=Hook::RegisterEngineTickPostCallback([this](Hook::TCallbackIterationData<void>&,UEngine* engine,float dt,bool idle){
                if(!idle) update(engine,dt);
            },{false,false,STR("DynamicTitleScreen"),STR("TitleMotion")});
        if(hook && settings.quietTitle) {
            travelHook=Hook::RegisterLoadMapPreCallback([this](Hook::TCallbackIterationData<bool>&,UEngine* engine,
                    FWorldContext&,const FURL&,UPendingNetGame*,FString&){
                Levels live{-1,-1};
                if(audio.tracking && profileLevels(engine,live)) audio.beforeTravel(live);
                else audio.beforeTravel({-1,-1});
            },{false,false,STR("DynamicTitleScreen"),STR("TitleProfile")});
            initHook=Hook::RegisterInitGameStatePostCallback([this](Hook::TCallbackIterationData<void>&,AGameModeBase* mode){
                initAudio(mode);
            },{false,false,STR("DynamicTitleScreen"),STR("QuietTitle")});
        }
        if(!hook) Output::send<LogLevel::Warning>(STR("[DynamicTitleScreen] Missing UMG library or engine tick.\n"));
    }
};
}
extern "C" __declspec(dllexport) CppUserModBase* start_mod(){ return new DynamicTitleScreen; }
extern "C" __declspec(dllexport) void uninstall_mod(CppUserModBase* mod){ delete mod; }
