#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "OPTypes.h"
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
	UFUNCTION(Server, Reliable) void ServerBuy(EOPItem Item);
	UFUNCTION(Client, Reliable) void ClientBuyOk();   // sound
	void HostGame(bool bBots);    // open Entry?listen
	void JoinGame(const FString& Ip);

	// --- additions ---
	FString IpText;               // typed IP field
	bool bIpFocus = false;
	void PlayBots();              // offline match with bots
	void SetMenuOpen(bool bOpen);
	void AddSensitivity(float Delta);
	void QuitGame();
	/** Character whose view we use (own pawn or spectated). */
	AOPCharacter* GetViewChar() const;

	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

protected:
	virtual void BeginPlay() override;
	void MouseX(float V);
	void MouseY(float V);
	AOPCharacter* GetOPChar() const;
	void CycleSlot(int32 Dir);
	void BuyKey(int32 Num);
	void SpectateNext();
	void UpdateSpectate(float DeltaTime);
#if !UE_BUILD_SHIPPING
	void TickDevTest(float DeltaTime);
#endif
	void SaveSettings();
	void ApplyCVars();

	void TickSounds();            // round jingles from the replicated phase
	EOPRoundPhase SndPhase = EOPRoundPhase::Warmup;
	bool bSndInit = false;
	float DeadTime = 0.f;
	TWeakObjectPtr<AOPCharacter> SpecTarget;
};
