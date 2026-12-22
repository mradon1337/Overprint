#include "Overprint.h"
#include "Modules/ModuleManager.h"
DEFINE_LOG_CATEGORY(LogOP);
#include "OPSettings.h"
#include "OPLagCompComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
class FOverprintModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		FDefaultGameModuleImpl::StartupModule();
		OPSettingsPreload();
#if !UE_BUILD_SHIPPING
		if (FParse::Param(FCommandLine::Get(), TEXT("OPLagSelfTest"))) UOPLagCompComponent::RunSelfTest();
#endif
	}
};
IMPLEMENT_PRIMARY_GAME_MODULE(FOverprintModule, Overprint, "Overprint");
