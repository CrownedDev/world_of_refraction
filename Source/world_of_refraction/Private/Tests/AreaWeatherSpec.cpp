// Q-S3

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WoRTestWorld.h"
#include "Combat/Mechanics/AreaWeatherData.h"

BEGIN_DEFINE_SPEC(FAreaWeatherSpec, "WoR.World.AreaWeather", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FWoRTestWorld> TestWorld;
END_DEFINE_SPEC(FAreaWeatherSpec)

void FAreaWeatherSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = MakeUnique<FWoRTestWorld>();
		TestTrue(TEXT("world"), TestWorld->Create());
	});

	AfterEach([this]() { TestWorld.Reset(); });

	It("keeps a level with no sky as it is, and says so", [this]()
	{
		UAreaWeatherData *Weather = NewObject<UAreaWeatherData>(GetTransientPackage());
		TestNull(TEXT("no sky in a bare world"), AreaWeather::FindSky(TestWorld->GetWorld()));
		TestFalse(TEXT("nothing to apply with no look"), AreaWeather::ApplyBeforeBeginPlay(TestWorld->GetWorld(), Weather));
		TestFalse(TEXT("nothing to apply with no area weather"), AreaWeather::ApplyBeforeBeginPlay(TestWorld->GetWorld(), nullptr));
		TestTrue(TEXT("the print names the missing sky"), AreaWeather::GetSkyString(TestWorld->GetWorld()).Contains(TEXT("no sky")));
		TestTrue(TEXT("the asset print names the missing look"), Weather->GetAreaWeatherString().Contains(TEXT("(none)")));
	});
}

#endif
