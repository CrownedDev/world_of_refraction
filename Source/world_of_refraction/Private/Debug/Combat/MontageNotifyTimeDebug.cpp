#include "Debug/Combat/MontageNotifyTimeDebug.h"

#if WITH_EDITOR

#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "AnimNotifyState_MotionWarping.h"
#include "Combat/CombatConstants.h"
#include "Combat/CombatNotify.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "RootMotionModifier_SkewWarp.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "WoRLog.h"

namespace
{
	FString GetNotifyClassName(const FAnimNotifyEvent &Event)
	{
		if (Event.Notify)
		{
			return Event.Notify->GetClass()->GetName();
		}
		return Event.NotifyStateClass ? Event.NotifyStateClass->GetClass()->GetName() : FString(TEXT("(named only)"));
	}

	UAnimMontage *LoadMontage(const FString &Path)
	{
		// accepts /Game/Folder/AM_Name as well as /Game/Folder/AM_Name.AM_Name
		const FString ObjectPath = Path.Contains(TEXT(".")) ? Path : Path + TEXT(".") + FPackageName::GetShortName(Path);
		UAnimMontage *Montage = LoadObject<UAnimMontage>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Montage)
		{
			UE_LOG(LogWoR, Warning, TEXT("[NotifyTime] No montage at %s"), *ObjectPath);
		}
		return Montage;
	}

	void ListNotifies(const TArray<FString> &Args)
	{
		if (Args.Num() != 1)
		{
			UE_LOG(LogWoR, Warning, TEXT("[NotifyTime] Usage: wor.Anim.ListNotifies <montage path>"));
			return;
		}
		if (const UAnimMontage *Montage = LoadMontage(Args[0]))
		{
			UE_LOG(LogWoR, Display, TEXT("%s"), *WoRMontageNotifyTime::GetNotifiesString(*Montage));
		}
	}

	void SetNotifyTimeCommand(const TArray<FString> &Args)
	{
		int32 Index = INDEX_NONE;
		if (Args.Num() != 3 || !LexTryParseString(Index, *Args[1]) || Args[1].Contains(TEXT(".")) || !Args[2].IsNumeric())
		{
			UE_LOG(LogWoR, Warning, TEXT("[NotifyTime] Usage: wor.Anim.SetNotifyTime <montage path> <index> <seconds>"));
			return;
		}
		UAnimMontage *Montage = LoadMontage(Args[0]);
		if (!Montage)
		{
			return;
		}
		const FString Refusal = WoRMontageNotifyTime::SetNotifyTime(*Montage, Index, FCString::Atof(*Args[2]));
		if (!Refusal.IsEmpty())
		{
			UE_LOG(LogWoR, Warning, TEXT("[NotifyTime] Refused: %s"), *Refusal);
			return;
		}
		const bool bSaved = WoRMontageNotifyTime::SaveMontage(*Montage);
		UE_LOG(LogWoR, Display, TEXT("[NotifyTime] Notify %s moved to %s s; %s\n%s"), *Args[1], *Args[2],
			   bSaved ? TEXT("saved") : TEXT("NOT saved (see the log above)"), *WoRMontageNotifyTime::GetNotifiesString(*Montage));
	}

	void AddNotifyCommand(const TArray<FString> &Args)
	{
		const int64 Family = Args.Num() == 3 ? StaticEnum<ECombatNotifyFamily>()->GetValueByNameString(Args[1]) : INDEX_NONE;
		if (Family == INDEX_NONE || !Args[2].IsNumeric())
		{
			UE_LOG(LogWoR, Warning, TEXT("[NotifyTime] Usage: wor.Anim.AddNotify <montage path> <Impact|Cast|VFX|SFX> <seconds>"));
			return;
		}
		UAnimMontage *Montage = LoadMontage(Args[0]);
		if (!Montage)
		{
			return;
		}
		const FString Refusal = WoRMontageNotifyTime::AddCombatNotify(*Montage, static_cast<ECombatNotifyFamily>(Family), FCString::Atof(*Args[2]));
		if (!Refusal.IsEmpty())
		{
			UE_LOG(LogWoR, Warning, TEXT("[NotifyTime] Refused: %s"), *Refusal);
			return;
		}
		const bool bSaved = WoRMontageNotifyTime::SaveMontage(*Montage);
		UE_LOG(LogWoR, Display, TEXT("[NotifyTime] %s notify added at %s s; %s\n%s"), *Args[1], *Args[2],
			   bSaved ? TEXT("saved") : TEXT("NOT saved (see the log above)"), *WoRMontageNotifyTime::GetNotifiesString(*Montage));
	}

	/** Empty when [Seconds, Seconds + Duration] fits inside the montage, else why not. */
	FString GetTimeRefusal(const UAnimMontage &Montage, float Seconds, float Duration)
	{
		const float Length = Montage.GetPlayLength();
		if (FMath::IsFinite(Seconds) && Seconds >= 0.0f && Seconds + Duration <= Length + UE_KINDA_SMALL_NUMBER)
		{
			return FString();
		}
		return FString::Printf(TEXT("%.3f s%s is outside %s (0 to %.3f s)"), Seconds,
							   Duration > 0.0f ? *FString::Printf(TEXT(" + its %.3f s duration"), Duration) : TEXT(""), *Montage.GetName(), Length);
	}

	void AddWarpCommand(const TArray<FString> &Args)
	{
		if ((Args.Num() != 3 && Args.Num() != 4) || !Args[1].IsNumeric() || !Args[2].IsNumeric())
		{
			UE_LOG(LogWoR, Warning, TEXT("[NotifyTime] Usage: wor.Anim.AddWarp <montage path> <start s> <duration s> [copy-from montage path]"));
			return;
		}
		UAnimMontage *Montage = LoadMontage(Args[0]);
		const UAnimMontage *CopyFrom = Args.Num() == 4 ? LoadMontage(Args[3]) : nullptr;
		if (!Montage || (Args.Num() == 4 && !CopyFrom))
		{
			return;
		}
		const FString Refusal = WoRMontageNotifyTime::AddWarpWindow(*Montage, FCString::Atof(*Args[1]), FCString::Atof(*Args[2]), CopyFrom);
		if (!Refusal.IsEmpty())
		{
			UE_LOG(LogWoR, Warning, TEXT("[NotifyTime] Refused: %s"), *Refusal);
			return;
		}
		const bool bSaved = WoRMontageNotifyTime::SaveMontage(*Montage);
		UE_LOG(LogWoR, Display, TEXT("[NotifyTime] Warp window added at %s s for %s s (%s); %s\n%s"), *Args[1], *Args[2],
			   CopyFrom ? *FString::Printf(TEXT("copied from %s"), *CopyFrom->GetName()) : TEXT("the game's settings"),
			   bSaved ? TEXT("saved") : TEXT("NOT saved (see the log above)"), *WoRMontageNotifyTime::GetNotifiesString(*Montage));
	}

	const UAnimNotifyState_MotionWarping *FindWarpState(const UAnimMontage &Montage)
	{
		for (const FAnimNotifyEvent &Event : Montage.Notifies)
		{
			if (const UAnimNotifyState_MotionWarping *State = Cast<UAnimNotifyState_MotionWarping>(Event.NotifyStateClass))
			{
				return State;
			}
		}
		return nullptr;
	}

	FAutoConsoleCommand GAddWarpCmd(
		TEXT("wor.Anim.AddWarp"),
		TEXT("EDITOR (S-101c): <montage path> <start s> <duration s> [copy-from montage path] - add a motion warping window and save the montage. ")
			TEXT("Copies the copy-from montage's warp settings, else the game's (skew warp to WarpTarget). Refuses a window outside the montage or a second one."),
		FConsoleCommandWithArgsDelegate::CreateStatic(&AddWarpCommand));

	FAutoConsoleCommand GAddNotifyCmd(
		TEXT("wor.Anim.AddNotify"),
		TEXT("EDITOR (S-101b): <montage path> <Impact|Cast|VFX|SFX> <seconds> - add a Combat Notify of that family at that time and save the montage. ")
			TEXT("Its index follows that family's existing notifies; refuses a time outside the montage."),
		FConsoleCommandWithArgsDelegate::CreateStatic(&AddNotifyCommand));

	FAutoConsoleCommand GListNotifiesCmd(
		TEXT("wor.Anim.ListNotifies"),
		TEXT("EDITOR (S-97): <montage path> - list its notifies: index, class, name, time, duration, a Combat Notify's telegraph lead."),
		FConsoleCommandWithArgsDelegate::CreateStatic(&ListNotifies));

	FAutoConsoleCommand GSetNotifyTimeCmd(
		TEXT("wor.Anim.SetNotifyTime"),
		TEXT("EDITOR (S-97): <montage path> <index> <seconds> - move one notify (a state keeps its duration) and save the montage. ")
			TEXT("Refuses a time outside the montage. Indices follow wor.Anim.ListNotifies and re-sort by time."),
		FConsoleCommandWithArgsDelegate::CreateStatic(&SetNotifyTimeCommand));
}

FString WoRMontageNotifyTime::GetNotifiesString(const UAnimMontage &Montage)
{
	FString Out = FString::Printf(TEXT("[NotifyTime] %s: %.3f s, %d notify(ies)"), *Montage.GetPathName(), Montage.GetPlayLength(), Montage.Notifies.Num());
	for (int32 Index = 0; Index < Montage.Notifies.Num(); ++Index)
	{
		const FAnimNotifyEvent &Event = Montage.Notifies[Index];
		const UCombatNotify *Combat = Cast<UCombatNotify>(Event.Notify);
		Out += FString::Printf(TEXT("\n  [%d] %s %s at %.3f s"), Index, *GetNotifyClassName(Event), *Event.NotifyName.ToString(), Event.GetTime());
		if (Event.GetDuration() > 0.0f)
		{
			Out += FString::Printf(TEXT(" for %.3f s"), Event.GetDuration());
		}
		if (Combat && Combat->TelegraphLeadSeconds > 0.0f)
		{
			Out += FString::Printf(TEXT(" (telegraph lead %.2f s)"), Combat->TelegraphLeadSeconds);
		}
	}
	return Out;
}

FString WoRMontageNotifyTime::SetNotifyTime(UAnimMontage &Montage, int32 Index, float Seconds)
{
	if (!Montage.Notifies.IsValidIndex(Index))
	{
		return FString::Printf(TEXT("%s has no notify %d (it has %d)"), *Montage.GetName(), Index, Montage.Notifies.Num());
	}
	FAnimNotifyEvent &Event = Montage.Notifies[Index];
	const float Duration = Event.GetDuration();
	const FString Refusal = GetTimeRefusal(Montage, Seconds, Duration);
	if (!Refusal.IsEmpty())
	{
		return Refusal;
	}
	Montage.Modify();
	Event.Link(&Montage, Seconds);
	Event.TriggerTimeOffset = GetTriggerTimeOffsetForType(Montage.CalculateOffsetForNotify(Seconds));
	if (Duration > 0.0f)
	{
		Event.SetDuration(Duration);
		Event.EndLink.Link(&Montage, Seconds + Duration);
		Event.EndTriggerTimeOffset = GetTriggerTimeOffsetForType(Montage.CalculateOffsetForNotify(Seconds + Duration));
	}
	Montage.RefreshCacheData();
	Montage.MarkPackageDirty();
	return FString();
}

FString WoRMontageNotifyTime::AddCombatNotify(UAnimMontage &Montage, ECombatNotifyFamily Family, float Seconds)
{
	const FString Refusal = GetTimeRefusal(Montage, Seconds, 0.0f);
	if (!Refusal.IsEmpty())
	{
		return Refusal;
	}
	// The index is the family's array position, so a new notify must come after the family's others in time.
	int32 NextIndex = 0;
	for (const FAnimNotifyEvent &Existing : Montage.Notifies)
	{
		const UCombatNotify *Combat = Cast<UCombatNotify>(Existing.Notify);
		if (!Combat || Combat->Family != Family)
		{
			continue;
		}
		if (Existing.GetTime() > Seconds)
		{
			return FString::Printf(TEXT("%.3f s is before %s at %.3f s: add a family's notifies in time order"), Seconds,
								   *Existing.NotifyName.ToString(), Existing.GetTime());
		}
		NextIndex = FMath::Max(NextIndex, Combat->Index + 1);
	}
	Montage.Modify();
	if (Montage.AnimNotifyTracks.IsEmpty())
	{
		Montage.AnimNotifyTracks.Add(FAnimNotifyTrack(TEXT("1"), FLinearColor::White));
	}
	UCombatNotify *Notify = NewObject<UCombatNotify>(&Montage, NAME_None, RF_Transactional);
	Notify->Family = Family;
	Notify->Index = NextIndex;
	Notify->PostEditChange(); // the family colour is set only in the constructor and on an edit
	FAnimNotifyEvent &Event = Montage.Notifies.AddDefaulted_GetRef();
	Event.Notify = Notify;
	Event.NotifyName = FName(Notify->GetNotifyName());
	Event.Guid = FGuid::NewGuid();
	Event.TrackIndex = 0;
	Event.Link(&Montage, Seconds);
	Event.TriggerTimeOffset = GetTriggerTimeOffsetForType(Montage.CalculateOffsetForNotify(Seconds));
	Notify->OnAnimNotifyCreatedInEditor(Event);
	Montage.RefreshCacheData();
	Montage.MarkPackageDirty();
	return FString();
}

FString WoRMontageNotifyTime::AddWarpWindow(UAnimMontage &Montage, float Start, float Duration, const UAnimMontage *CopyFrom)
{
	if (!FMath::IsFinite(Duration) || Duration <= 0.0f)
	{
		return FString::Printf(TEXT("a warp window needs a duration over 0 s (got %.3f)"), Duration);
	}
	const FString Refusal = GetTimeRefusal(Montage, Start, Duration);
	if (!Refusal.IsEmpty())
	{
		return Refusal;
	}
	if (FindWarpState(Montage))
	{
		return FString::Printf(TEXT("%s already has a warp window: move it with wor.Anim.SetNotifyTime"), *Montage.GetName());
	}
	const UAnimNotifyState_MotionWarping *Source = CopyFrom ? FindWarpState(*CopyFrom) : nullptr;
	if (CopyFrom && !Source)
	{
		return FString::Printf(TEXT("%s has no warp window to copy"), *CopyFrom->GetName());
	}
	Montage.Modify();
	if (Montage.AnimNotifyTracks.IsEmpty())
	{
		Montage.AnimNotifyTracks.Add(FAnimNotifyTrack(TEXT("1"), FLinearColor::White));
	}
	UAnimNotifyState_MotionWarping *State = Source ? DuplicateObject(Source, &Montage)
												   : NewObject<UAnimNotifyState_MotionWarping>(&Montage, NAME_None, RF_Transactional);
	State->SetFlags(RF_Transactional);
	if (!Source)
	{
		// the game's own settings, as LightHitMontageBuilder makes them; the engine default has no warp target name
		URootMotionModifier_SkewWarp *Warp = NewObject<URootMotionModifier_SkewWarp>(State, NAME_None, RF_Transactional);
		Warp->WarpTargetName = CombatConstants::WARP_TARGET_NAME;
		Warp->bSubtractRemainingRootMotion = true;
		State->RootMotionModifier = Warp;
	}
	FAnimNotifyEvent &Event = Montage.Notifies.AddDefaulted_GetRef();
	Event.NotifyStateClass = State;
	Event.NotifyName = FName(State->GetNotifyName());
	Event.Guid = FGuid::NewGuid();
	Event.TrackIndex = 0;
	Event.Link(&Montage, Start);
	Event.TriggerTimeOffset = GetTriggerTimeOffsetForType(Montage.CalculateOffsetForNotify(Start));
	Event.SetDuration(Duration);
	Event.EndLink.Link(&Montage, Start + Duration);
	Event.EndTriggerTimeOffset = GetTriggerTimeOffsetForType(Montage.CalculateOffsetForNotify(Start + Duration));
	State->OnAnimNotifyCreatedInEditor(Event);
	Montage.RefreshCacheData();
	Montage.MarkPackageDirty();
	return FString();
}

bool WoRMontageNotifyTime::SaveMontage(UAnimMontage &Montage)
{
	UPackage *Package = Montage.GetPackage();
	if (!Package || Package == GetTransientPackage())
	{
		UE_LOG(LogWoR, Warning, TEXT("[NotifyTime] %s is transient: not saved"), *Montage.GetName());
		return false;
	}
	const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	Args.Error = GLog;
	const bool bSaved = UPackage::SavePackage(Package, &Montage, *File, Args);
	if (!bSaved)
	{
		UE_LOG(LogWoR, Error, TEXT("[NotifyTime] Saving %s to %s failed"), *Package->GetName(), *File);
	}
	return bSaved;
}

#endif
