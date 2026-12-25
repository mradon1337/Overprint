#include "OPSettings.h"
#include "OPVisuals.h"
#include "RHI.h"
#include "RHIGlobals.h"
#include "OPSound.h"
#include "OPEnv.h"
#include "OPLoading.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Components/DirectionalLightComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Framework/Application/SlateApplication.h"
#include "UObject/UObjectIterator.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

static const TCHAR* GSec = TEXT("Overprint");

namespace
{
	bool GMenuOpen = false, GInactive = false, GHooked = false;

	void SetCV(const TCHAR* Name, float V)
	{
		if (IConsoleVariable* CV = IConsoleManager::Get().FindConsoleVariable(Name)) CV->Set(V, ECVF_SetByConsole);
	}
	void SetCVi(const TCHAR* Name, int32 V)
	{
		if (IConsoleVariable* CV = IConsoleManager::Get().FindConsoleVariable(Name)) CV->Set(V, ECVF_SetByConsole);
	}

	struct FActionInfo { const TCHAR* Id; const TCHAR* Name; FName Key0; };
	const FActionInfo GActions[(int32)EOPAction::Count] = {
		{ TEXT("Forward"), TEXT("Do przodu"), "W" }, { TEXT("Back"), TEXT("Do tyłu"), "S" },
		{ TEXT("Left"), TEXT("W lewo"), "A" }, { TEXT("Right"), TEXT("W prawo"), "D" },
		{ TEXT("Jump"), TEXT("Skok"), "SpaceBar" }, { TEXT("Crouch"), TEXT("Kucanie"), "LeftControl" },
		{ TEXT("Walk"), TEXT("Cichy chód"), "LeftShift" }, { TEXT("Fire"), TEXT("Strzał"), "LeftMouseButton" },
		{ TEXT("Scope"), TEXT("Luneta / przybliżenie"), "RightMouseButton" }, { TEXT("Reload"), TEXT("Przeładowanie"), "R" },
		{ TEXT("Use"), TEXT("Użyj (bomba)"), "E" },
		{ TEXT("Slot1"), TEXT("Broń główna"), "One" }, { TEXT("Slot2"), TEXT("Pistolet"), "Two" },
		{ TEXT("Slot3"), TEXT("Dym"), "Three" }, { TEXT("Slot4"), TEXT("Błysk"), "Four" }, { TEXT("Slot5"), TEXT("Ładunek"), "Five" },
		{ TEXT("Buy"), TEXT("Sklep"), "B" }, { TEXT("Scoreboard"), TEXT("Tabela wyników"), "Tab" },
		{ TEXT("Report"), TEXT("Zgłoś błąd"), "F8" },
	};

	void PresetValues(EOPGfxPreset P, FOPSettings& S)
	{
		switch (P)
		{
		case EOPGfxPreset::Low:    S.RenderScale = 75;  S.AA = 1; S.Shadows = 1;  S.Decor = 1; S.Effects = 0; S.PostFx = 0; break;
		case EOPGfxPreset::Medium: S.RenderScale = 100; S.AA = 2; S.Shadows = 2;  S.Decor = 1; S.Effects = 1; S.PostFx = 1; break;
		case EOPGfxPreset::High:   S.RenderScale = 100; S.AA = 3; S.Shadows = 3;  S.Decor = 2; S.Effects = 2; S.PostFx = 2; break;
		case EOPGfxPreset::Ultra:  S.RenderScale = 125; S.AA = 3; S.Shadows = 3;  S.Decor = 2; S.Effects = 2; S.PostFx = 2; break;
		default: break;
		}
	}
}

FOPSettings::FOPSettings() { ResetKeys(); }

void FOPSettings::ResetKeys()
{
	for (int32 i = 0; i < (int32)EOPAction::Count; ++i) { Keys[i][0] = FKey(GActions[i].Key0); Keys[i][1] = FKey(); }
}
void FOPSettings::ResetVideo() { Fov = 100.f; Gamma = 2.2f; MenuFps = 120; bShowStats = true; bLowLatency = true; UiScale = 1.f; }
void FOPSettings::ResetGraphics() { Preset = EOPGfxPreset::High; PresetValues(Preset, *this); GfxAuto = 0; }
void FOPSettings::ResetMouse() { Sens = 1.f; ScopeMul = 0.4f; bInvertY = false; }
void FOPSettings::ResetCrosshair() { XhColor = FColor(51, 255, 102); XhLen = 9.f; XhGap = 3.f; XhThick = 2.f; XhOpacity = 1.f; bXhDot = false; bXhOutline = true; bXhDynamic = true; }
void FOPSettings::ResetAudio() { VolMaster = VolEffects = VolSteps = VolUI = 1.f; }

void FOPSettings::ApplyPreset(EOPGfxPreset P) { Preset = P; PresetValues(P, *this); }

void FOPSettings::DetectPreset()
{
	for (int32 p = 0; p < 4; ++p)
	{
		FOPSettings T; PresetValues((EOPGfxPreset)p, T);
		if (T.RenderScale == RenderScale && T.AA == AA && T.Shadows == Shadows && T.Decor == Decor && T.Effects == Effects && T.PostFx == PostFx) { Preset = (EOPGfxPreset)p; return; }
	}
	Preset = EOPGfxPreset::Custom;
}

void FOPSettings::Clamp()
{
	Fov = FMath::Clamp(Fov, 80.f, 110.f);
	UiScale = FMath::Clamp(UiScale, 0.8f, 1.2f);
	BotLevel = FMath::Clamp(BotLevel, 0, 2);
	GameType = FMath::Clamp(GameType, 0, 1);
	Gamma = FMath::Clamp(Gamma, 1.6f, 2.8f);
	MenuFps = (MenuFps <= 0) ? 0 : FMath::Clamp(MenuFps, 30, 1000);
	RenderScale = FMath::Clamp(RenderScale, 50, 150);
	AA = FMath::Clamp(AA, 0, 3);
	Shadows = FMath::Clamp(Shadows, 0, 3);
	Decor = FMath::Clamp(Decor, 0, 2);
	Effects = FMath::Clamp(Effects, 0, 2);
	PostFx = FMath::Clamp(PostFx, 0, 2);
	Sens = FMath::Clamp(Sens, 0.05f, 20.f);
	ScopeMul = FMath::Clamp(ScopeMul, 0.1f, 2.f);
	XhLen = FMath::Clamp(XhLen, 0.f, 40.f);
	XhGap = FMath::Clamp(XhGap, 0.f, 30.f);
	XhThick = FMath::Clamp(XhThick, 1.f, 8.f);
	XhOpacity = FMath::Clamp(XhOpacity, 0.1f, 1.f);
	VolMaster = FMath::Clamp(VolMaster, 0.f, 1.f); VolEffects = FMath::Clamp(VolEffects, 0.f, 1.f);
	VolSteps = FMath::Clamp(VolSteps, 0.f, 1.f); VolUI = FMath::Clamp(VolUI, 0.f, 1.f);
	for (auto& K : Keys) for (FKey& Key : K) if (Key.IsValid() && !CanBind(Key)) Key = FKey();
}

void FOPSettings::Load()
{
	auto F = [&](const TCHAR* K, float& V) { float T; if (GConfig->GetFloat(GSec, K, T, GGameUserSettingsIni) && FMath::IsFinite(T)) V = T; };
	auto I = [&](const TCHAR* K, int32& V) { int32 T; if (GConfig->GetInt(GSec, K, T, GGameUserSettingsIni)) V = T; };
	auto B = [&](const TCHAR* K, bool& V) { bool T; if (GConfig->GetBool(GSec, K, T, GGameUserSettingsIni)) V = T; };
	F(TEXT("Fov"), Fov); F(TEXT("Gamma"), Gamma); I(TEXT("MenuFps"), MenuFps); B(TEXT("ShowStats"), bShowStats); B(TEXT("LowLatencyOn"), bLowLatency); B(TEXT("CamShake"), bCamShake); B(TEXT("MapEdits"), bMapEdits);
	F(TEXT("UiScale"), UiScale); I(TEXT("BotLevel"), BotLevel); I(TEXT("GameType"), GameType);
	int32 P = (int32)Preset; I(TEXT("Preset"), P); Preset = (EOPGfxPreset)FMath::Clamp(P, 0, 4);
	I(TEXT("RenderScale"), RenderScale); I(TEXT("AA"), AA); I(TEXT("Shadows"), Shadows); I(TEXT("Decor"), Decor); I(TEXT("Effects"), Effects); I(TEXT("PostFx"), PostFx);
	I(TEXT("GfxAuto"), GfxAuto);
	F(TEXT("Sensitivity"), Sens); F(TEXT("ScopeMul"), ScopeMul); B(TEXT("InvertY"), bInvertY);
	FString Col; if (GConfig->GetString(GSec, TEXT("XhColor"), Col, GGameUserSettingsIni) && Col.Len() == 6) XhColor = FColor::FromHex(Col);
	F(TEXT("XhLen"), XhLen); F(TEXT("XhGap"), XhGap); F(TEXT("XhThick"), XhThick); F(TEXT("XhOpacity"), XhOpacity);
	B(TEXT("XhDot"), bXhDot); B(TEXT("XhOutline"), bXhOutline); B(TEXT("XhDynamic"), bXhDynamic);
	F(TEXT("VolMaster"), VolMaster); F(TEXT("VolEffects"), VolEffects); F(TEXT("VolSteps"), VolSteps); F(TEXT("VolUI"), VolUI);
	for (int32 a = 0; a < (int32)EOPAction::Count; ++a)
		for (int32 s = 0; s < 2; ++s)
		{
			FString V;
			if (GConfig->GetString(GSec, *FString::Printf(TEXT("Key_%s_%d"), GActions[a].Id, s), V, GGameUserSettingsIni))
				Keys[a][s] = V.IsEmpty() ? FKey() : FKey(*V);
		}
	Clamp();
	// a key may appear only once (broken file): the first action keeps it
	for (int32 a = 0; a < (int32)EOPAction::Count; ++a)
		for (int32 s = 0; s < 2; ++s)
			if (Keys[a][s].IsValid())
				for (int32 b = a; b < (int32)EOPAction::Count; ++b)
					for (int32 t = (b == a ? s + 1 : 0); t < 2; ++t)
						if (Keys[b][t] == Keys[a][s]) Keys[b][t] = FKey();
}

void FOPSettings::Save() const
{
	auto F = [&](const TCHAR* K, float V) { GConfig->SetFloat(GSec, K, V, GGameUserSettingsIni); };
	auto I = [&](const TCHAR* K, int32 V) { GConfig->SetInt(GSec, K, V, GGameUserSettingsIni); };
	auto B = [&](const TCHAR* K, bool V) { GConfig->SetBool(GSec, K, V, GGameUserSettingsIni); };
	F(TEXT("Fov"), Fov); F(TEXT("Gamma"), Gamma); I(TEXT("MenuFps"), MenuFps); B(TEXT("ShowStats"), bShowStats); B(TEXT("LowLatencyOn"), bLowLatency); B(TEXT("CamShake"), bCamShake); B(TEXT("MapEdits"), bMapEdits);
	F(TEXT("UiScale"), UiScale); I(TEXT("BotLevel"), BotLevel); I(TEXT("GameType"), GameType);
	I(TEXT("Preset"), (int32)Preset);
	I(TEXT("RenderScale"), RenderScale); I(TEXT("AA"), AA); I(TEXT("Shadows"), Shadows); I(TEXT("Decor"), Decor); I(TEXT("Effects"), Effects); I(TEXT("PostFx"), PostFx);
	I(TEXT("GfxAuto"), GfxAuto);
	F(TEXT("Sensitivity"), Sens); F(TEXT("ScopeMul"), ScopeMul); B(TEXT("InvertY"), bInvertY);
	GConfig->SetString(GSec, TEXT("XhColor"), *FString::Printf(TEXT("%02X%02X%02X"), XhColor.R, XhColor.G, XhColor.B), GGameUserSettingsIni);
	F(TEXT("XhLen"), XhLen); F(TEXT("XhGap"), XhGap); F(TEXT("XhThick"), XhThick); F(TEXT("XhOpacity"), XhOpacity);
	B(TEXT("XhDot"), bXhDot); B(TEXT("XhOutline"), bXhOutline); B(TEXT("XhDynamic"), bXhDynamic);
	F(TEXT("VolMaster"), VolMaster); F(TEXT("VolEffects"), VolEffects); F(TEXT("VolSteps"), VolSteps); F(TEXT("VolUI"), VolUI);
	for (int32 a = 0; a < (int32)EOPAction::Count; ++a)
		for (int32 s = 0; s < 2; ++s)
			GConfig->SetString(GSec, *FString::Printf(TEXT("Key_%s_%d"), GActions[a].Id, s), Keys[a][s].IsValid() ? *Keys[a][s].GetFName().ToString() : TEXT(""), GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

bool FOPSettings::CanBind(const FKey& K)
{
	if (!K.IsValid() || K.IsGamepadKey() || K.IsAnalog()) return false;
	return K != EKeys::Escape && K != EKeys::F1 && K != EKeys::MouseScrollUp && K != EKeys::MouseScrollDown;
}

EOPAction FOPSettings::ActionOf(const FKey& K) const
{
	for (int32 a = 0; a < (int32)EOPAction::Count; ++a)
		if (Keys[a][0] == K || Keys[a][1] == K) return (EOPAction)a;
	return EOPAction::Count;
}

bool FOPSettings::ActionDown(const APlayerController* PC, EOPAction A) const
{
	const FKey* K = Keys[(int32)A];
	// a tap shorter than one frame is already released when the frame looks at the key: count the press itself too
	auto Down = [PC](const FKey& Key) { return Key.IsValid() && (PC->IsInputKeyDown(Key) || PC->WasInputKeyJustPressed(Key)); };
	return Down(K[0]) || Down(K[1]);
}

FString FOPSettings::Bind(EOPAction A, int32 Slot, const FKey& K)
{
	FString Lost;
	if (K.IsValid())
	{
		for (int32 a = 0; a < (int32)EOPAction::Count; ++a)
			for (int32 s = 0; s < 2; ++s)
				if (Keys[a][s] == K && !(a == (int32)A && s == Slot))
				{
					Keys[a][s] = FKey();
					if (a != (int32)A) Lost = OPActionName((EOPAction)a);
				}
	}
	Keys[(int32)A][Slot] = K;
	return Lost;
}

FOPSettings& OPS()
{
	static FOPSettings S;      // built on first use: the action table above must exist already
	static bool bLoaded = false;
	if (!bLoaded) { bLoaded = true; S.Load(); }
	return S;
}

FString OPActionName(EOPAction A) { return GActions[FMath::Clamp((int32)A, 0, (int32)EOPAction::Count - 1)].Name; }

FString OPKeyName(const FKey& K)
{
	if (!K.IsValid()) return TEXT("—");
	static const TMap<FName, const TCHAR*> Map = {
		{ "LeftMouseButton", TEXT("LPM") }, { "RightMouseButton", TEXT("PPM") }, { "MiddleMouseButton", TEXT("ŚPM") },
		{ "ThumbMouseButton", TEXT("Mysz 4") }, { "ThumbMouseButton2", TEXT("Mysz 5") }, { "SpaceBar", TEXT("Spacja") },
		{ "LeftShift", TEXT("Lewy Shift") }, { "RightShift", TEXT("Prawy Shift") }, { "LeftControl", TEXT("Lewy Ctrl") }, { "RightControl", TEXT("Prawy Ctrl") },
		{ "LeftAlt", TEXT("Lewy Alt") }, { "RightAlt", TEXT("Prawy Alt") }, { "Tab", TEXT("Tab") }, { "CapsLock", TEXT("Caps Lock") },
		{ "Enter", TEXT("Enter") }, { "BackSpace", TEXT("Backspace") }, { "Zero", TEXT("0") }, { "One", TEXT("1") }, { "Two", TEXT("2") }, { "Three", TEXT("3") },
		{ "Four", TEXT("4") }, { "Five", TEXT("5") }, { "Six", TEXT("6") }, { "Seven", TEXT("7") }, { "Eight", TEXT("8") }, { "Nine", TEXT("9") },
		{ "Up", TEXT("Strzałka ↑") }, { "Down", TEXT("Strzałka ↓") }, { "Left", TEXT("Strzałka ←") }, { "Right", TEXT("Strzałka →") },
	};
	if (const TCHAR* const* F = Map.Find(K.GetFName())) return *F;
	return K.GetDisplayName(false).ToString().ToUpper();
}

// ---------------------------------------------------------------------------------------------------- module start

/** A player who has never had a settings file gets the graphics level measured (OPGfxAuto); everybody else keeps what is saved. */
static void CheckFirstRun()
{
	int32 Old = 0; FString P;
	bool bMeasure = !GConfig->GetInt(GSec, TEXT("DisplayInit"), Old, GGameUserSettingsIni) && !GConfig->GetString(GSec, TEXT("Preset"), P, GGameUserSettingsIni);
#if !UE_BUILD_SHIPPING
	// timed and scripted runs must not change their own settings (-OPGfxAuto asks for the measurement all the same)
	const TCHAR* Cmd = FCommandLine::Get();
	for (const TCHAR* Sw : { TEXT("OPBench"), TEXT("OPPerf"), TEXT("OPTour"), TEXT("OPMenuShots"), TEXT("OPNoLoading") })
		if (FParse::Param(Cmd, Sw)) bMeasure = false;
	if (FParse::Param(Cmd, TEXT("OPGfxAuto"))) bMeasure = true;
#endif
	if (!bMeasure) return;
	FOPSettings& S = OPS();
	// graphics built into the processor: the pipelines are built for Low first, so a weak machine does not have to build them twice
	if (GRHIDeviceIsIntegrated) S.ApplyPreset(EOPGfxPreset::Low);
	S.GfxAuto = 1;
	S.Save();
}

void OPSettingsPreload()
{
	OPS();
	CheckFirstRun();
	// first run: borderless window at the desktop resolution, no v-sync, no fps limit (the engine reads these right after this)
	int32 Init = 0;
	if (!GConfig->GetInt(GSec, TEXT("DisplayInit"), Init, GGameUserSettingsIni) || Init < 1)
	{
		const TCHAR* G = TEXT("/Script/Engine.GameUserSettings");
		GConfig->SetInt(G, TEXT("FullscreenMode"), 1, GGameUserSettingsIni);
		GConfig->SetInt(G, TEXT("LastConfirmedFullscreenMode"), 1, GGameUserSettingsIni);
		GConfig->SetInt(G, TEXT("PreferredFullscreenMode"), 1, GGameUserSettingsIni);
		GConfig->SetBool(G, TEXT("bUseVSync"), false, GGameUserSettingsIni);
		GConfig->SetFloat(G, TEXT("FrameRateLimit"), 0.f, GGameUserSettingsIni);
		GConfig->SetInt(GSec, TEXT("DisplayInit"), 1, GGameUserSettingsIni);
	}
#if PLATFORM_WINDOWS
	// borderless always means the real pixel size of the monitor (older settings may hold the size divided by the Windows scaling)
	int32 WinMode = 1;
	GConfig->GetInt(TEXT("/Script/Engine.GameUserSettings"), TEXT("FullscreenMode"), WinMode, GGameUserSettingsIni);
	DEVMODEW Dm = {}; Dm.dmSize = sizeof(Dm);
	if (WinMode == 1 && ::EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &Dm) && Dm.dmPelsWidth >= 1024 && Dm.dmPelsHeight >= 576)
	{
		const TCHAR* G = TEXT("/Script/Engine.GameUserSettings");
		for (const TCHAR* K : { TEXT("ResolutionSizeX"), TEXT("LastUserConfirmedResolutionSizeX") }) GConfig->SetInt(G, K, (int32)Dm.dmPelsWidth, GGameUserSettingsIni);
		for (const TCHAR* K : { TEXT("ResolutionSizeY"), TEXT("LastUserConfirmedResolutionSizeY") }) GConfig->SetInt(G, K, (int32)Dm.dmPelsHeight, GGameUserSettingsIni);
		UE_LOG(LogTemp, Display, TEXT("OPSET borderless %dx%d at %d Hz"), (int32)Dm.dmPelsWidth, (int32)Dm.dmPelsHeight, (int32)Dm.dmDisplayFrequency);
	}
#endif
	// graphics cvars before the first frame (the world adds shadows and decoration later)
	OPApplyGraphics(nullptr);
}

// ---------------------------------------------------------------------------------------------------- apply

void OPApplyGraphics(UWorld*)
{
	const FOPSettings& S = OPS();
	// another AA method / sample count means new pipeline states: show the warm-up screen again until they are built
	static int32 LastAA = -1;
	if (LastAA >= 0 && LastAA != S.AA) OPLoading::Restart();
	LastAA = S.AA;
	SetCV(TEXT("r.ScreenPercentage"), (float)S.RenderScale);
	// the "Efekty obrazu" level alone decides bloom and vignette (the values themselves are in OPApplyLook)
	SetCVi(TEXT("r.BloomQuality"), OPLookLevel() >= 2 ? 1 : 0);
	SetCVi(TEXT("r.Tonemapper.Quality"), OPLookLevel() >= 1 ? 2 : 0);
	SetCVi(TEXT("r.AntiAliasingMethod"), S.AA == 0 ? 0 : (S.AA == 1 ? 1 : 3));
	SetCVi(TEXT("r.MSAACount"), S.AA == 2 ? 2 : 4);
	static const int32 Res[4] = { 256, 512, 1024, 2048 };
	static const int32 Casc[4] = { 1, 1, 2, 3 };
	static const float Dist[4] = { 0.4f, 0.5f, 0.75f, 1.f };
	SetCVi(TEXT("r.Shadow.MaxCSMResolution"), Res[S.Shadows]);
	SetCVi(TEXT("r.Shadow.CSM.MaxCascades"), Casc[S.Shadows]);
	SetCV(TEXT("r.Shadow.DistanceScale"), Dist[S.Shadows]);
#if !UE_BUILD_SHIPPING
	{ int32 F; if (FParse::Value(FCommandLine::Get(), TEXT("OPMsaa="), F)) SetCVi(TEXT("r.MSAACount"), F); }   // test of a cold pipeline cache
#endif
	if (GEngine) GEngine->DisplayGamma = S.Gamma;
}

void OPApplyWorld(UWorld* World)
{
	if (!World) return;
	const FOPSettings& S = OPS();
	static const int32 Casc[4] = { 1, 1, 2, 3 };
	static const float Dist[4] = { 2500.f, 3000.f, 4200.f, 5500.f };
	for (TObjectIterator<UDirectionalLightComponent> It; It; ++It)
	{
		UDirectionalLightComponent* L = *It;
		if (L->GetWorld() != World) continue;
		L->SetCastShadows(S.Shadows > 0);
		L->SetDynamicShadowCascades(Casc[S.Shadows]);
		L->SetDynamicShadowDistanceMovableLight(Dist[S.Shadows]);
	}
	for (TActorIterator<AOPEnv> It(World); It; ++It) { It->SetDecorLevel(S.Decor); It->RefreshLook(); }
}

void OPApplyFpsLimit()
{
	const FOPSettings& S = OPS();
	UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	const float Game = U ? U->GetFrameRateLimit() : 0.f;
	const float Lim = (GMenuOpen || GInactive) ? (float)S.MenuFps : Game;
	SetCV(TEXT("t.MaxFPS"), Lim);
}

void OPSetMenuOpen(bool bOpen)
{
	GMenuOpen = bOpen;
	OPApplyFpsLimit();
}

void OPApplyLowLatency(UWorld* World)
{
	if (GEngine && World) GEngine->Exec(World, OPS().bLowLatency ? TEXT("ReflexMode=1") : TEXT("ReflexMode=0"));
	SetCVi(TEXT("r.OneFrameThreadLag"), (OPS().bLowLatency && !IsRHIDeviceNVIDIA()) ? 0 : 1);
}

void OPApplyAll(UWorld* World)
{
	OPApplyGraphics(World);
	OPApplyWorld(World);
	if (UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr) SetCVi(TEXT("r.VSync"), U->IsVSyncEnabled() ? 1 : 0);
	if (!GHooked && FSlateApplication::IsInitialized())
	{
		GHooked = true;
		FSlateApplication::Get().OnApplicationActivationStateChanged().AddLambda([](bool bActive) { GInactive = !bActive; OPApplyFpsLimit(); });
	}
	OPApplyFpsLimit();
	if (OPS().bLowLatency) OPApplyLowLatency(World);
}

float OPFov(bool bScoped)
{
	const float Base = bScoped ? 40.f : OPS().Fov;
	float Aspect = 16.f / 9.f;
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
	{
		const FIntPoint Sz = GEngine->GameViewport->Viewport->GetSizeXY();
		if (Sz.X > 0 && Sz.Y > 0) Aspect = (float)Sz.X / Sz.Y;
	}
	const float T = FMath::Tan(FMath::DegreesToRadians(Base * 0.5f)) * Aspect / (16.f / 9.f);
	return FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(T)) * 2.f, 20.f, 150.f);
}

float OPDebrisScale() { static const float V[3] = { 0.25f, 0.6f, 1.f }; return V[FMath::Clamp(OPS().Effects, 0, 2)]; }

float OPSoundGain(uint8 Id)
{
	const FOPSettings& S = OPS();
	float G = S.VolEffects;
	switch ((EOPSound)Id)
	{
	case EOPSound::Step: case EOPSound::Land: G = S.VolSteps; break;
	case EOPSound::HitBody: case EOPSound::HitHead: case EOPSound::Kill: case EOPSound::Buy: case EOPSound::RoundStart:
	case EOPSound::RoundWin: case EOPSound::RoundLose: case EOPSound::BombPlanted: case EOPSound::Defused: G = S.VolUI; break;
	default: break;
	}
	return S.VolMaster * G;
}

// ---------------------------------------------------------------------------------------------------- display

FOPDisplayState OPGetDisplay()
{
	FOPDisplayState D;
	if (UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		D.Mode = (int32)U->GetFullscreenMode();
		D.Res = U->GetScreenResolution();
		D.FpsLimit = U->GetFrameRateLimit();
		D.bVSync = U->IsVSyncEnabled();
	}
	return D;
}

void OPSetDisplayMode(int32 Mode, FIntPoint Res)
{
	UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!U) return;
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("OPMenuShots")))
	{
		UE_LOG(LogTemp, Display, TEXT("OPSET window change skipped in the unattended test (mode %d %dx%d)"), Mode, Res.X, Res.Y);
		return;
	}
#endif
	U->SetFullscreenMode((EWindowMode::Type)FMath::Clamp(Mode, 0, 2));
	if (Mode != 1) U->SetScreenResolution(Res);
	U->ApplyResolutionSettings(false);
}

void OPSetVSync(bool bOn)
{
	if (UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr) { U->SetVSyncEnabled(bOn); U->SaveSettings(); }
	SetCVi(TEXT("r.VSync"), bOn ? 1 : 0);
}

void OPSetFpsLimit(float Limit, bool bSave)
{
	if (UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr) { U->SetFrameRateLimit(Limit); if (bSave) U->SaveSettings(); }
	OPApplyFpsLimit();
}

void OPSaveAll()
{
	OPS().Save();
	if (UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr) U->SaveSettings();
}

void OPConfirmDisplay()
{
	if (UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr) { U->ConfirmVideoMode(); U->SaveSettings(); }
}

TArray<FIntPoint> OPResolutions()
{
	TArray<FIntPoint> R;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(R);
	if (R.Num() == 0) UKismetSystemLibrary::GetConvenientWindowedResolutions(R);
	if (UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr) { R.AddUnique(U->GetDesktopResolution()); R.AddUnique(U->GetScreenResolution()); }
	R.RemoveAll([](const FIntPoint& P) { return P.X < 1024 || P.Y < 576; });
	R.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	return R;
}
