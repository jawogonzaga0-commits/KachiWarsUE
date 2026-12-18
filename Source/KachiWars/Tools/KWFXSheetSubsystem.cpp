#include "Tools/KWFXSheetSubsystem.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NiagaraActor.h"
#include "NiagaraComponent.h"
#include "TimerManager.h"

bool UKWFXSheetSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	const UWorld* World = Cast<UWorld>(Outer);
	float Seconds = 0.f;
	return World && World->IsGameWorld() && FParse::Value(FCommandLine::Get(), TEXT("KWAutoShot="), Seconds);
#endif
}

void UKWFXSheetSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	float Seconds = 5.f;
	FParse::Value(FCommandLine::Get(), TEXT("KWAutoShot="), Seconds);
	for (TActorIterator<ANiagaraActor> It(&InWorld); It; ++It)
	{
		for (const FName& Tag : It->Tags)
		{
			float Age = 0.f;
			if (!FParse::Value(*Tag.ToString(), TEXT("KWFXAge="), Age))
			{
				continue;
			}
			TWeakObjectPtr<UNiagaraComponent> Comp = It->GetNiagaraComponent();
			FTimerHandle Handle;
			InWorld.GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Comp]()
			{
				if (Comp.IsValid())
				{
					Comp->Activate(true);
				}
			}), FMath::Max(0.05f, Seconds - Age), false);
		}
	}
}
