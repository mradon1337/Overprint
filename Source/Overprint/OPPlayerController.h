#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "OPTypes.h"
#include "OPBuyWheel.h"
#include "OPPlayerController.generated.h"
class AOPCharacter;

/** All keyboard and mouse input, buy RPC, menu, spectating after death. */
UCLASS()
class OVERPRINT_API AOPPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	AOPPlayerController();
	float Sensitivity = 1.f;      // CS scale: 0.022 deg per count
	bool bBuyMenu = false, bMenu = false, bScoreboard = false;
	FOPBuyWheel Wheel;            // open while bBuyMenu
	void SetBuyOpen(bool bOpen);
	void WheelPick(int32 Sector);
	void WheelBack();             // one level up, from the categories closes
	UFUNCTION(Server, Reliable) void ServerBuy(EOPItem Item);
	UFUNCTION(Client, Reliable) void ClientBuyOk();   // sound
	UFUNCTION(Client, Reliable) void ClientBombIdle();   // his bomb went to the floor because he did nothing
	double BombIdleUntil = 0;                            // the HUD says so until then
	/** The loading screen of this player is gone (the deathmatch waits with his first respawn). */
	UFUNCTION(Server, Reliable) void ServerWorldReady();
	bool bWorldReady = false, bWorldReadySent = false;
	bool CanOpenBuy() const;
	void HostGame(bool bBots);    // open Entry?listen
	void JoinGame(const FString& Ip);

	// --- additions ---
	FString IpText;               // typed IP field
	bool bIpFocus = false;
	void PlayBots();              // offline match with bots
	void OpenMapEditor();         // this map without bots and rounds, with the editor (OPMapEditor)
	void PlayRange();             // recoil practice (AOPRange)
	void SetMenuOpen(bool bOpen);
	void AddSensitivity(float Delta);
	void QuitGame();
	/** Character whose view we use (own pawn or spectated). */
	AOPCharacter* GetViewChar() const;

	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void PawnLeavingGame() override;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

protected:
	virtual void BeginPlay() override;
	void MouseX(float V);
	void MouseY(float V);
	AOPCharacter* GetOPChar() const;
	void CycleSlot(int32 Dir);
	void SpectateNext();
	/** Living teammate to watch (not yourself); After = the one before it in the cycle, or null. */
	AOPCharacter* NextMate(const AOPCharacter* After) const;
	void UpdateSpectate(float DeltaTime);
#if !UE_BUILD_SHIPPING
	void TickDevTest(float DeltaTime);
	/** -OPAuto: the local player plays by itself (buy, walk to nearest enemy, strafe, aim at the rendered body, fire) and logs OPNET stats. */
	void TickAuto(float DeltaTime);
	bool bAutoOn = false, bAutoJump = false, bAutoCrouch = false;
	FVector AutoMove = FVector::ZeroVector;     // world space movement direction (zero = stand)
	float AutoStrafe = 0.f; double AutoStrafeUntil = 0, AutoJumpAt = 0, AutoJumpUntil = 0, AutoCrouchAt = 0, AutoCrouchUntil = 0, AutoBuyAt = 0;
	TArray<FVector> AutoPath; int32 AutoPathIdx = 0; double AutoRepathAt = 0; FVector AutoStuckRef = FVector::ZeroVector; double AutoStuckT = 0;
	struct FAutoJit { FVector Prev = FVector::ZeroVector; float PrevDisp = 0.f, Acc = 0.f; bool bInit = false, bHaveDisp = false; };
	TMap<TWeakObjectPtr<AOPCharacter>, FAutoJit> AutoJit;
	double AutoStatT = 0; float AutoJitJump = 0.f, AutoJitDev = 0.f; int32 AutoStalls = 0, AutoFrames = 0; float AutoMaxDt = 0.f, AutoPrevDt = 0.016f;
#endif
	void SaveSettings();
	void ApplyCVars();

	void TickSounds();            // round jingles from the replicated phase
	EOPRoundPhase SndPhase = EOPRoundPhase::Warmup;
	bool bSndInit = false;
	double DmCollectedAt = 0;
	double CollectAt = 0;         // garbage collection asked for in the buy time (see TickSounds)
	float DeadTime = 0.f;
	TWeakObjectPtr<AOPCharacter> SpecTarget;
};
