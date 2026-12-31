#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/** Rebindable actions. Esc/F1 (menu), mouse wheel (slot cycling) and the digits in the buy menu stay fixed. */
enum class EOPAction : uint8
{
	Forward, Back, Left, Right, Jump, Crouch, Walk, Fire, Scope, Reload, Use,
	Slot1, Slot2, Slot3, Slot4, Slot5, Buy, Scoreboard, Report,
	Count
};

enum class EOPGfxPreset : uint8 { Low, Medium, High, Ultra, Custom };

/** Everything the player can change. One instance (OPS()), saved in GameUserSettings.ini section [Overprint]. */
struct FOPSettings
{
	// ---- video (window mode, resolution, v-sync and the in-game limit live in UGameUserSettings)
	float Fov = 100.f;             // horizontal at 16:9, 80..110
	float Gamma = 2.2f;            // 1.6..2.8
	int32 MenuFps = 120;           // limit in the menu and when the window is in the background (0 = none)
	bool bShowStats = true;        // FPS / ping counter
	bool bCamShake = true;        // explosion camera shake (presentation only)
	float UiScale = 1.f;           // size of the HUD, 0.8..1.2 (the menu always fits the screen)
	bool bMapEdits = true;         // matches use the player's own version of the map (map editor)
	int32 BotLevel = 1;            // bots in matches started from the menu: 0 easy, 1 normal, 2 hard
	int32 GameType = 0;            // match started from the menu: 0 bomb 5 v 5, 1 deathmatch
	bool bLowLatency = true;       // NVIDIA Reflex; other cards: game thread waits for the renderer (one frame less in the queue)

	// ---- graphics
	EOPGfxPreset Preset = EOPGfxPreset::High;
	int32 RenderScale = 100;       // percent 50..150
	int32 AA = 3;                  // 0 off, 1 FXAA, 2 MSAA 2x, 3 MSAA 4x
	int32 Shadows = 3;             // 0 off, 1 low, 2 medium, 3 high
	int32 Decor = 2;               // 0 off, 1 reduced, 2 full
	int32 Effects = 2;             // 0 low, 1 medium, 2 full (debris amount)
	int32 PostFx = 2;              // "Efekty obrazu": 0 low (plain), 1 medium (grading, bloom), 2 high (+ cloud shadows, sun shafts)
	int32 GfxAuto = 0;             // automatic level (OPGfxAuto): 0 the player's own choice, 1 to be measured, 2 chosen by measurement

	// ---- mouse
	float Sens = 1.f;              // CS scale, 0.022 deg per count
	float ScopeMul = 0.4f;         // sensitivity multiplier while scoped
	bool bInvertY = false;

	// ---- crosshair
	FColor XhColor = FColor(51, 255, 102);
	float XhLen = 9.f, XhGap = 3.f, XhThick = 2.f, XhOpacity = 1.f;
	bool bXhDot = false, bXhOutline = true, bXhDynamic = true;

	// ---- audio
	float VolMaster = 1.f, VolEffects = 1.f, VolSteps = 1.f, VolUI = 1.f;

	// ---- keys (two per action)
	FKey Keys[(int32)EOPAction::Count][2];

	FOPSettings();
	void ResetKeys();
	void ResetVideo();
	void ResetGraphics();
	void ResetMouse();
	void ResetCrosshair();
	void ResetAudio();
	void Clamp();
	void Load();
	void Save() const;
	/** Applies a preset to the graphics fields (not for Custom). */
	void ApplyPreset(EOPGfxPreset P);
	/** Recomputes Preset: the matching one, otherwise Custom. */
	void DetectPreset();

	EOPAction ActionOf(const FKey& K) const;
	bool ActionDown(const class APlayerController* PC, EOPAction A) const;
	/** Binds a key; the key is taken away from any other action. Returns the name of the action that lost it (empty if none). */
	FString Bind(EOPAction A, int32 Slot, const FKey& K);
	static bool CanBind(const FKey& K);
};

OVERPRINT_API FOPSettings& OPS();
OVERPRINT_API FString OPActionName(EOPAction A);
OVERPRINT_API FString OPKeyName(const FKey& K);

/** Called from the module startup: loads settings, writes first-run display defaults before the engine reads them. */
void OPSettingsPreload();

/** Applies graphics cvars, gamma, v-sync, fps limit, shadows and decoration in the given world. Cheap to call again. */
OVERPRINT_API void OPApplyAll(UWorld* World);
OVERPRINT_API void OPApplyGraphics(UWorld* World);
OVERPRINT_API void OPApplyWorld(UWorld* World);      // sun shadows + decoration level (objects that exist in the world)
OVERPRINT_API void OPApplyFpsLimit();                 // game limit, or the menu limit while the menu is open / window inactive
OVERPRINT_API void OPSetMenuOpen(bool bOpen);
OVERPRINT_API void OPApplyLowLatency(UWorld* World);

/** Horizontal field of view for the real aspect ratio (Hor+ from the 16:9 value). bScoped uses the sniper zoom. */
OVERPRINT_API float OPFov(bool bScoped);
/** Debris amount multiplier from the Effects setting. */
OVERPRINT_API float OPDebrisScale();
/** Sound gain from the volume settings. */
OVERPRINT_API float OPSoundGain(uint8 SoundId);

/** Display (UGameUserSettings) helpers used by the menu. */
struct FOPDisplayState { int32 Mode = 1; FIntPoint Res = FIntPoint(1920, 1080); float FpsLimit = 0; bool bVSync = false; };
OVERPRINT_API FOPDisplayState OPGetDisplay();
OVERPRINT_API void OPSetDisplayMode(int32 Mode, FIntPoint Res);   // applies window mode + resolution now
OVERPRINT_API void OPSetVSync(bool bOn);
OVERPRINT_API void OPSetFpsLimit(float Limit, bool bSave = true);
OVERPRINT_API void OPSaveAll();                          // [Overprint] section and GameUserSettings
OVERPRINT_API void OPConfirmDisplay();
OVERPRINT_API TArray<FIntPoint> OPResolutions();
