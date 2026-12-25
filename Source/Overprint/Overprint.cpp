#include "Overprint.h"
#include "Modules/ModuleManager.h"
DEFINE_LOG_CATEGORY(LogOP);
#include "OPSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/CoreDelegates.h"
#include "OPRecoil.h"
#include "OPLagCompComponent.h"
#include "OPFrameLog.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
FString& OPNetMessage() { static FString Message; return Message; }

static void OPSetNetMessage(const TCHAR* Text)
{
	if (OPNetMessage().IsEmpty()) OPNetMessage() = Text; // one failure raises several events: the first one says what happened
}

static void OPOnNetworkFailure(UWorld* World, UNetDriver*, ENetworkFailure::Type Type, const FString& Error)
{
	const bool bCannotStart = Type == ENetworkFailure::NetDriverCreateFailure || Type == ENetworkFailure::NetDriverListenFailure;
	const ENetMode Mode = World ? World->GetNetMode() : NM_Standalone;
	// on a host these events are about one leaving client
	if ((Mode == NM_ListenServer || Mode == NM_DedicatedServer) && !bCannotStart) return;
	UE_LOG(LogTemp, Display, TEXT("OPNET failure %s: %s"), ENetworkFailure::ToString(Type), *Error);
	if (bCannotStart) OPSetNetMessage(TEXT("Nie udało się uruchomić sieci. Sprawdź, czy port UDP 7777 nie jest zajęty."));
	else if (Error.Contains(TEXT("OP_SERVER_FULL"))) OPSetNetMessage(TEXT("Serwer jest pełny (10 graczy)."));
	else if (Mode == NM_Client) OPSetNetMessage(TEXT("Utracono połączenie z hostem."));
	else OPSetNetMessage(TEXT("Nie udało się dołączyć. Sprawdź adres i to, czy host już gra."));
}

static void OPOnTravelFailure(UWorld*, ETravelFailure::Type Type, const FString& Error)
{
	UE_LOG(LogTemp, Display, TEXT("OPNET travel failure %s: %s"), ETravelFailure::ToString(Type), *Error);
	OPSetNetMessage(TEXT("Nie udało się dołączyć. Sprawdź adres i to, czy host już gra."));
}

class FOverprintModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		FDefaultGameModuleImpl::StartupModule();
		OPSettingsPreload();
		FCoreDelegates::GetOnPostEngineInit().AddLambda([]()
		{
			if (!GEngine) return;
			GEngine->OnNetworkFailure().AddStatic(&OPOnNetworkFailure);
			GEngine->OnTravelFailure().AddStatic(&OPOnTravelFailure);
		});
#if !UE_BUILD_SHIPPING
		if (FParse::Param(FCommandLine::Get(), TEXT("OPLagSelfTest"))) UOPLagCompComponent::RunSelfTest();
		if (FParse::Param(FCommandLine::Get(), TEXT("OPRecoilTest"))) OPRecoil::SelfTest();
		if (FParse::Param(FCommandLine::Get(), TEXT("OPRecoilDump"))) OPRecoil::Dump();
		OPFrameLogStart();
#endif
	}
};
IMPLEMENT_PRIMARY_GAME_MODULE(FOverprintModule, Overprint, "Overprint");
