#include "Infrastructure/FSFootsteps.h"

#include "FGCharacterPlayer.h"
#include "FieldSurveyor.h"
#include "GameObjects/FSSurveyTablet.h"

#if !WITH_EDITOR
#include "Patching/NativeHookManager.h"
#endif

void FFSFootsteps::Listen()
{
#if !WITH_EDITOR
	SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGCharacterBase::PlayFootstepEffect_Implementation, GetMutableDefault<AFGCharacterPlayer>(),
		[](AFGCharacterBase* Character, int32 FootDown, bool bPlaySound)
		{
			const AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(Character);
			if (!Player || !Player->IsLocallyControlled())
			{
				return;
			}
			if (AFSSurveyTablet* Tablet = Cast<AFSSurveyTablet>(Player->GetEquipmentInSlot(EEquipmentSlot::ES_ARMS)))
			{
				Tablet->FootDown();
			}
		});
	UE_LOG(LogFieldSurveyor, Log, TEXT("Field Surveyor: listening for footfalls, for the tablet's sway"));
#endif
}
