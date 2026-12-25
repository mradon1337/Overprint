// The unattended test of the menu and the settings (-OPMenuShots), dev builds only.
#include "OPMenu.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "UObject/UObjectIterator.h"
#include "Overprint.h"
#include "OPHUD.h"
#include "OPPlayerController.h"
#include "OPSettings.h"
#include "OPUi.h"
#include "OPUiDraw.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"

// ---------------------------------------------------------------------------------------------------- unattended test (-OPMenuShots)

#if !UE_BUILD_SHIPPING
#include "OPEnv.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformProperties.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/DirectionalLightComponent.h"
#include "UObject/UObjectIterator.h"
#include "OPSound.h"

bool FOPMenu::TestRunning()
{
	if (!bTestInit) { bTestInit = true; bTest = FParse::Param(FCommandLine::Get(), TEXT("OPMenuShots")); }
	return bTest;
}

void FOPMenu::Check(const TCHAR* Name, bool bOk, const FString& Info)
{
	UE_LOG(LogTemp, Display, TEXT("OPSET %s %s %s"), bOk ? TEXT("ok") : TEXT("fail"), Name, *Info);
}

void FOPMenu::ClickHit(const TCHAR* Name, float Frac)
{
	FHit* Ht = Find(FName(Name));
	if (!Ht) { Check(Name, false, TEXT("widget not found")); return; }
	const FVector2D P(Ht->X + Ht->W * Frac, Ht->Y + Ht->H * 0.5f);
	MouseDown(P); MouseUp();
}

void FOPMenu::Shot(const FString& Name)
{
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Shots/set_%s_%s.png"), *ResTag, *Name), true, false);
}

static float CVF(const TCHAR* N)
{
	IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(N);
	return V ? V->GetFloat() : -999.f;
}

void FOPMenu::TestTick(AOPHUD* InHud)
{
	Hud = InHud; PC = Hud->PC;
	if (!PC) return;
	if (Steps.Num() == 0)
	{
		ResTag = FString::Printf(TEXT("%dx%d"), (int32)Hud->W, (int32)Hud->H);
		FOPSettings Backup = OPS();
		auto Step = [this](int32 Wait, TFunction<void()> F) { Steps.Add({ Wait, MoveTemp(F) }); };
		Step(150, [] {});
		Step(3, [this] { PC->SetMenuOpen(true); });
		Step(3, [this] { Shot(TEXT("main")); });
		Step(20, [this] { ClickHit(TEXT("main.mode.1")); Check(TEXT("mode_pick"), OPS().GameType == 1); });
		Step(3, [this] { Shot(TEXT("main_dm")); });
		Step(10, [this] { FOPSettings T; T.Load(); Check(TEXT("mode_saved"), T.GameType == 1); ClickHit(TEXT("main.mode.0")); });
		Step(20, [this] { ClickHit(TEXT("main.bot.2")); Check(TEXT("bot_level_pick"), OPS().BotLevel == 2); });
		Step(3, [this] { if (FHit* Ht = Find(TEXT("main.bot.0"))) FakeMouse = FVector2D(Ht->X + 20, Ht->Y + 10); Shot(TEXT("main_hard")); });
		Step(10, [this] { FakeMouse = FVector2D(-1, -1); FOPSettings T; T.Load(); Check(TEXT("bot_level_saved"), T.BotLevel == 2); ClickHit(TEXT("main.bot.1")); });
		Step(20, [this] { Page = 1; Tab = 0; SyncPending(); });
		for (int32 t = 0; t < 5; ++t)
		{
			Step(4, [this, t] { Tab = t; });
			Step(20, [this, t] { Shot(FString::Printf(TEXT("tab%d"), t)); });
		}
		// hover + drag look (Obraz)
		Step(4, [this] { Tab = 0; });
		Step(3, [this] { if (FHit* Ht = Find(TEXT("vsync"))) FakeMouse = FVector2D(Ht->X + 20, Ht->Y + Ht->H * 0.5f); });
		Step(3, [this] { Shot(TEXT("hover")); });
		Step(20, [this] { FakeMouse = FVector2D(-1, -1); Tab = 2; });
		Step(3, [this]
		{
			if (FHit* Ht = Find(TEXT("xh.len"))) { MouseDown(FVector2D(Ht->X + Ht->W * 0.35f, Ht->Y + Ht->H * 0.5f)); FakeMouse = FVector2D(Ht->X + Ht->W * 0.35f, Ht->Y + Ht->H * 0.5f); }
		});
		Step(3, [this] { Shot(TEXT("drag")); });
		Step(20, [this] { MouseUp(); FakeMouse = FVector2D(-1, -1); });

		// ---- mouse tab: sliders, typed value, toggles, swatches, persistence
		Step(4, [this] { Tab = 2; });
		Step(3, [this]
		{
			ClickHit(TEXT("sens"), 0.2f);
			Check(TEXT("slider_click"), FMath::IsNearlyEqual(OPS().Sens, 1.04f, 0.02f), FString::Printf(TEXT("%.3f"), OPS().Sens));
			FHit* Ht = Find(TEXT("sens"));
			MouseDown(FVector2D(Ht->X + Ht->W * 0.2f, Ht->Y + 5));
			DragTo(FVector2D(Ht->X + Ht->W * 0.8f, Ht->Y + 5)); MouseUp();
			Check(TEXT("slider_drag"), FMath::IsNearlyEqual(OPS().Sens, 4.01f, 0.03f), FString::Printf(TEXT("%.3f"), OPS().Sens));
			ClickHit(TEXT("sens.v"));
			Check(TEXT("edit_begin"), EditName == FName(TEXT("sens.v")));
			Key(EKeys::One, IE_Pressed, false); Key(EKeys::Period, IE_Pressed, false); Key(EKeys::Three, IE_Pressed, false); Key(EKeys::Five, IE_Pressed, false);
			Key(EKeys::Enter, IE_Pressed, false);
			Check(TEXT("typed_value"), FMath::IsNearlyEqual(OPS().Sens, 1.35f, 0.001f), FString::Printf(TEXT("%.3f"), OPS().Sens));
			ClickHit(TEXT("sens.v")); for (TCHAR c : FString(TEXT("99"))) Key(c == '9' ? EKeys::Nine : EKeys::Zero, IE_Pressed, false); Key(EKeys::Enter, IE_Pressed, false);
			Check(TEXT("typed_clamp"), FMath::IsNearlyEqual(OPS().Sens, 5.f, 0.001f), FString::Printf(TEXT("%.3f"), OPS().Sens));
			ClickHit(TEXT("sens.v")); Key(EKeys::One, IE_Pressed, false); Key(EKeys::Period, IE_Pressed, false); Key(EKeys::Three, IE_Pressed, false); Key(EKeys::Five, IE_Pressed, false); Key(EKeys::Enter, IE_Pressed, false);
			FString Ini; FFileHelper::LoadFileToString(Ini, *(FPaths::GeneratedConfigDir() / ANSI_TO_TCHAR(FPlatformProperties::PlatformName()) / TEXT("GameUserSettings.ini")));   // the editor and a packaged game keep it in different folders
			Check(TEXT("saved_to_file"), Ini.Contains(TEXT("Sensitivity=1.35")) && Ini.Contains(TEXT("[Overprint]")), *FPaths::GeneratedConfigDir());
			FOPSettings T; T.Sens = 9.f; T.Load();
			Check(TEXT("load_roundtrip"), FMath::IsNearlyEqual(T.Sens, 1.35f, 0.001f));
			TestBool = OPS().bInvertY; ClickHit(TEXT("invy"));
			Check(TEXT("toggle_on"), OPS().bInvertY != TestBool);
			ClickHit(TEXT("xh.col.5")); Check(TEXT("swatch"), OPS().XhColor == FColor(255, 60, 60));
			ClickHit(TEXT("xh.len"), 1.f); Check(TEXT("xh_len"), FMath::IsNearlyEqual(OPS().XhLen, 40.f, 0.01f));
			ClickHit(TEXT("xh.dot")); Check(TEXT("xh_dot"), OPS().bXhDot);
			ClickHit(TEXT("xh.col.0")); ClickHit(TEXT("xh.len"), 0.225f); ClickHit(TEXT("xh.dot"));
			// broken values in the ini are clamped
			FOPSettings Bad; Bad.Fov = 999.f; Bad.RenderScale = -5; Bad.Sens = -2.f; Bad.XhThick = 100.f; Bad.Clamp();
			Check(TEXT("clamp_broken"), Bad.Fov == 110.f && Bad.RenderScale == 50 && Bad.Sens == 0.05f && Bad.XhThick == 8.f);
		});
		Step(3, [this] { ClickHit(TEXT("invy")); Check(TEXT("toggle_off"), OPS().bInvertY == TestBool); });
		Step(10, [this] { Shot(TEXT("mouse_after")); });

		// ---- controls
		Step(4, [this] { Tab = 4; });
		Step(3, [this]
		{
			FOPSettings& O = OPS();
			ClickHit(TEXT("key.4.0")); Check(TEXT("capture_start"), bCapture);
			Key(EKeys::G, IE_Pressed, false);
			Check(TEXT("rebind"), O.Keys[(int32)EOPAction::Jump][0] == EKeys::G && O.ActionOf(EKeys::G) == EOPAction::Jump && O.ActionOf(EKeys::SpaceBar) == EOPAction::Count);
			ClickHit(TEXT("key.5.0")); Key(EKeys::G, IE_Pressed, false);
			Check(TEXT("conflict"), O.Keys[(int32)EOPAction::Crouch][0] == EKeys::G && !O.Keys[(int32)EOPAction::Jump][0].IsValid() && Toast.Contains(TEXT("Skok")), Toast);
			ClickHit(TEXT("key.0.1")); Check(TEXT("capture_cancel_before"), bCapture); Check(TEXT("esc_in_capture"), Escape() && !bCapture);
			ClickHit(TEXT("key.7.1")); Key(EKeys::RightAlt, IE_Pressed, false);
			UE_LOG(LogTemp, Display, TEXT("OPSET fire keys %s / %s"), *O.Keys[7][0].ToString(), *O.Keys[7][1].ToString());
			Check(TEXT("second_slot"), O.Keys[(int32)EOPAction::Fire][1] == EKeys::RightAlt && O.Keys[(int32)EOPAction::Fire][0] == EKeys::LeftMouseButton);
			Check(TEXT("reject_esc"), !FOPSettings::CanBind(EKeys::Escape) && !FOPSettings::CanBind(EKeys::MouseScrollUp));
			FHit* Ht = Find(TEXT("key.1.0")); MouseRight(FVector2D(Ht->X + 5, Ht->Y + 5));
			Check(TEXT("right_click_clear"), !O.Keys[(int32)EOPAction::Back][0].IsValid());
			Shot(TEXT("controls_changed"));
		});
		Step(20, [this]
		{
			ClickHit(TEXT("reset"));
			FOPSettings D;
			bool bSame = true; for (int32 a = 0; a < (int32)EOPAction::Count; ++a) for (int32 s = 0; s < 2; ++s) bSame &= OPS().Keys[a][s] == D.Keys[a][s];
			Check(TEXT("reset_keys"), bSame);
		});

		// ---- graphics
		Step(4, [this] { Tab = 1; });
		Step(3, [this]
		{
			ClickHit(TEXT("preset.0"));
			Check(TEXT("preset_low"), OPS().RenderScale == 75 && OPS().AA == 1 && OPS().Preset == EOPGfxPreset::Low);
			Check(TEXT("cvar_scale"), FMath::IsNearlyEqual(CVF(TEXT("r.ScreenPercentage")), 75.f), FString::Printf(TEXT("%.1f"), CVF(TEXT("r.ScreenPercentage"))));
			Check(TEXT("cvar_aa"), FMath::IsNearlyEqual(CVF(TEXT("r.AntiAliasingMethod")), 1.f));
			ClickHit(TEXT("shadows.0"));
			bool bSunShadow = true, bFound = false;
			for (TObjectIterator<UDirectionalLightComponent> It; It; ++It) if (It->GetWorld() == PC->GetWorld()) { bFound = true; bSunShadow = It->CastShadows; }
			Check(TEXT("shadows_off_sun"), bFound && !bSunShadow && OPS().Preset == EOPGfxPreset::Custom);
			ClickHit(TEXT("decor.0"));
			// all of the dressing, whoever draws it: instances of everything in the world that is visible now
			auto Drawn = [W = PC->GetWorld()]()
			{
				int32 N = 0;
				for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
					if (It->GetWorld() == W && It->IsRegistered() && It->IsVisible())
					{
						const UInstancedStaticMeshComponent* M = Cast<UInstancedStaticMeshComponent>(*It);
						N += M ? M->GetInstanceCount() : 1;
					}
				return N;
			};
			const int32 Vis = Drawn();
			ClickHit(TEXT("decor.1"));
			const int32 Vis1 = Drawn();
			ClickHit(TEXT("decor.2"));
			const int32 Vis2 = Drawn();
			Check(TEXT("decor_off"), Vis < Vis1, FString::Printf(TEXT("off %d"), Vis));
			Check(TEXT("decor_levels"), Vis2 > Vis1, FString::Printf(TEXT("reduced %d full %d"), Vis1, Vis2));
			ClickHit(TEXT("effects.0")); Check(TEXT("effects_scale"), FMath::IsNearlyEqual(OPDebrisScale(), 0.25f));
			ClickHit(TEXT("scale"), 1.f); Check(TEXT("scale_slider"), OPS().RenderScale == 150 && FMath::IsNearlyEqual(CVF(TEXT("r.ScreenPercentage")), 150.f));
			ClickHit(TEXT("preset.3")); Check(TEXT("preset_ultra"), OPS().RenderScale == 125 && OPS().Preset == EOPGfxPreset::Ultra);
			Check(TEXT("shadows_back_on"), FMath::IsNearlyEqual(CVF(TEXT("r.Shadow.MaxCSMResolution")), 2048.f));
			ClickHit(TEXT("preset.2")); Check(TEXT("preset_high"), OPS().Preset == EOPGfxPreset::High && FMath::IsNearlyEqual(CVF(TEXT("r.MSAACount")), 4.f));
		});
		Step(10, [this] { Shot(TEXT("gfx_after")); });
		// the line shown after the level was chosen by measurement
		Step(10, [this] { OPS().GfxAuto = 2; });
		Step(3, [this] { Check(TEXT("gfxauto_button"), Find(TEXT("gfxauto")) != nullptr); Shot(TEXT("gfx_auto")); });
		Step(10, [this] { OPS().GfxAuto = 0; });

		// ---- display
		Step(4, [this] { Tab = 0; });
		Step(3, [this]
		{
			ClickHit(TEXT("vsync")); Check(TEXT("vsync_on"), OPGetDisplay().bVSync && FMath::IsNearlyEqual(CVF(TEXT("r.VSync")), 1.f));
			ClickHit(TEXT("fps.r"));
			Check(TEXT("fps_limit_set"), FMath::IsNearlyEqual(OPGetDisplay().FpsLimit, 60.f), FString::Printf(TEXT("%.0f"), OPGetDisplay().FpsLimit));
			Check(TEXT("fps_menu_limit"), FMath::IsNearlyEqual(CVF(TEXT("t.MaxFPS")), 120.f), FString::Printf(TEXT("t.MaxFPS %.0f with the menu open"), CVF(TEXT("t.MaxFPS"))));
			OPSetMenuOpen(false); Check(TEXT("fps_game_limit"), FMath::IsNearlyEqual(CVF(TEXT("t.MaxFPS")), 60.f)); OPSetMenuOpen(true);
		});
		Step(3, [this] { ClickHit(TEXT("vsync")); Check(TEXT("vsync_off"), !OPGetDisplay().bVSync && FMath::IsNearlyEqual(CVF(TEXT("r.VSync")), 0.f)); });
		for (int32 i = 0; i < 6; ++i) Step(2, [this] { ClickHit(TEXT("fps.r")); });
		Step(3, [this]
		{
			Check(TEXT("fps_own_row"), Find(TEXT("fps.own")) != nullptr);
			ClickHit(TEXT("fps.own"), 0.5f);
			Check(TEXT("fps_own_value"), OPGetDisplay().FpsLimit > 300.f && OPGetDisplay().FpsLimit < 700.f, FString::Printf(TEXT("%.0f"), OPGetDisplay().FpsLimit));
			Shot(TEXT("fps_own"));
		});
		Step(10, [this] { OPSetFpsLimit(0.f); bOwnFps = false; });
		Step(3, [this]
		{
			ClickHit(TEXT("fov"), 1.f); Check(TEXT("fov_max"), OPS().Fov == 110.f);
			const FIntPoint Sz = GEngine->GameViewport->Viewport->GetSizeXY();
			const float Asp = (float)Sz.X / Sz.Y;
			const float Exp = FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(55.f)) * Asp / (16.f / 9.f))) * 2.f;
			Check(TEXT("fov_hor_plus"), FMath::IsNearlyEqual(OPFov(false), Exp, 0.05f), FString::Printf(TEXT("aspect %.3f -> %.2f (expected %.2f), scoped %.2f"), Asp, OPFov(false), Exp, OPFov(true)));
			ClickHit(TEXT("fov"), 0.f); Check(TEXT("fov_min"), OPS().Fov == 80.f);
			ClickHit(TEXT("fov"), 0.667f); Check(TEXT("fov_100"), OPS().Fov == 100.f);
			ClickHit(TEXT("gamma"), 0.f); Check(TEXT("gamma_applied"), FMath::IsNearlyEqual(GEngine->DisplayGamma, 1.6f, 0.01f), FString::Printf(TEXT("%.2f"), GEngine->DisplayGamma));
			ClickHit(TEXT("gamma"), 0.5f);
			ClickHit(TEXT("stats")); Check(TEXT("stats_off"), !OPS().bShowStats); ClickHit(TEXT("stats"));
			Check(TEXT("lowlat_default"), OPS().bLowLatency); ClickHit(TEXT("lowlat")); Check(TEXT("lowlat_flag"), !OPS().bLowLatency);
			const bool bH = GEngine->Exec(PC->GetWorld(), TEXT("ReflexMode=1"));
			Check(TEXT("reflex_exec_handled"), bH, TEXT("Reflex console handler present"));
			ClickHit(TEXT("lowlat"));
			// window mode confirm flow (the real window change is skipped in this test)
			ClickHit(TEXT("mode.2")); Check(TEXT("pending_mode"), PendMode == 2);
		});
		Step(3, [this]
		{
			Check(TEXT("apply_enabled"), Find(TEXT("apply")) != nullptr);
			Shot(TEXT("pending"));
		});
		Step(12, [this]
		{
			PendMode = OPGetDisplay().Mode;
			BeginConfirm(OPGetDisplay().Mode, OPGetDisplay().Res);
		});
		Step(5, [this]
		{
			Check(TEXT("confirm_open"), bConfirm && Find(TEXT("confirm.keep")) && Find(TEXT("confirm.revert")) && !Find(TEXT("back")));
			Shot(TEXT("confirm"));
		});
		Step(20, [this]
		{
			ConfirmEnd = Now() - 1.0;   // the 10 s are over
		});
		Step(5, [this] { Check(TEXT("confirm_timeout_revert"), !bConfirm); BeginConfirm(OPGetDisplay().Mode, OPGetDisplay().Res); });
		Step(5, [this] { ClickHit(TEXT("confirm.keep")); Check(TEXT("confirm_keep"), !bConfirm); });

		// ---- audio
		Step(4, [this] { Tab = 3; });
		Step(3, [this]
		{
			ClickHit(TEXT("vol.master"), 0.5f); ClickHit(TEXT("vol.ui"), 0.25f);
			Check(TEXT("vol_sliders"), FMath::IsNearlyEqual(OPS().VolMaster, 0.5f, 0.01f) && FMath::IsNearlyEqual(OPS().VolUI, 0.25f, 0.01f));
			Check(TEXT("sound_gain"), FMath::IsNearlyEqual(OPSoundGain((uint8)EOPSound::HitBody), 0.125f, 0.01f) && FMath::IsNearlyEqual(OPSoundGain((uint8)EOPSound::ShotPistol), 0.5f, 0.01f));
			ClickHit(TEXT("reset"));
			Check(TEXT("audio_reset"), OPS().VolMaster == 1.f && OPS().VolUI == 1.f);
		});
		Step(4, [this] { Page = 0; });
		Step(4, [this] { Check(TEXT("main_buttons"), Find(TEXT("main.settings")) && Find(TEXT("main.bots")) && Find(TEXT("main.quit"))); });
		Step(4, [this] { PC->SetMenuOpen(false); });
		Step(4, [this] { Check(TEXT("menu_closed_fps"), FMath::IsNearlyEqual(CVF(TEXT("t.MaxFPS")), OPGetDisplay().FpsLimit)); });
		Step(20, [this, Backup]
		{
			OPS() = Backup; OPSaveAll();
			UE_LOG(LogTemp, Display, TEXT("OPSET done %s"), *ResTag);
			FPlatformMisc::RequestExit(false);
		});
	}
	if (Countdown > 0) { --Countdown; return; }
	if (StepIdx < Steps.Num())
	{
		FStep& St = Steps[StepIdx++];
		Countdown = St.Wait;
		St.Fn();
	}
}
#endif
