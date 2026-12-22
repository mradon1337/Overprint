#include "Overprint.h"
#include "Modules/ModuleManager.h"
DEFINE_LOG_CATEGORY(LogOP);
#include "OPSettings.h"
class FOverprintModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override { FDefaultGameModuleImpl::StartupModule(); OPSettingsPreload(); }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FOverprintModule, Overprint, "Overprint");
