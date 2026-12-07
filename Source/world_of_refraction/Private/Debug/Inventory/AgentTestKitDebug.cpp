
#include "Debug/Inventory/AgentTestKitDebug.h"

#if !UE_BUILD_SHIPPING

#include "AssetRegistry/IAssetRegistry.h"
#include "Character/CharacterData.h"
#include "Character/CharacterDataComponent.h"
#include "Character/CombatCharacter.h"
#include "Debug/Inventory/GiveTestWeaponsDebug.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/Apparel/ApparelData.h"
#include "Equipment/Crystals/EvolutionInventoryComponent.h"
#include "Equipment/Crystals/EvolutionItemData.h"
#include "Equipment/Rings/RingData.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/InventoryConstants.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Loadout/Entries/FApparelEntry.h"
#include "Party/Party.h"
#include "Party/PartyInteractionComponent.h"
#include "Party/PartySessionSubsystem.h"
#include "Pool/PoolSubsystem.h"
#include "Skills/Definitions/AbilityData.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Trial/TrialRunSubsystem.h"
#include "WoRLog.h"

namespace
{
	constexpr float TEST_KIT_SCREEN_SECONDS = 10.0f;
	constexpr int32 MAX_ASSETS_PER_KIND = 30;

	template <class TAsset>
	TArray<TAsset *> LoadKind(bool bLongestNameFirst = false)
	{
		TArray<FAssetData> Found;
		IAssetRegistry::GetChecked().GetAssetsByClass(TAsset::StaticClass()->GetClassPathName(), Found, /*bSearchSubClasses=*/true);
		Found.Sort([bLongestNameFirst](const FAssetData &A, const FAssetData &B)
		{
			const int32 LengthA = A.AssetName.GetStringLength();
			const int32 LengthB = B.AssetName.GetStringLength();
			return bLongestNameFirst && LengthA != LengthB ? LengthA > LengthB : A.AssetName.LexicalLess(B.AssetName);
		});
		TArray<TAsset *> Loaded;
		for (int32 Index = 0; Index < Found.Num() && Loaded.Num() < MAX_ASSETS_PER_KIND; ++Index)
		{
			if (TAsset *Asset = Cast<TAsset>(Found[Index].GetAsset()))
			{
				Loaded.Add(Asset);
			}
		}
		return Loaded;
	}

	// S-33i-b (S-33i PIE check 8): one piece outside every class kit, so "a non-kit piece keeps its tier after a run" can be checked;
	// an asset no kit wears when there is one, else a copy of a kit's (a kit piece is known by its id, not its asset)
	FString GiveNonKitApparel(UPoolSubsystem &Pool, FName OwnerKey, const TArray<UApparelData *> &Pieces)
	{
		TSet<FGuid> KitIDs;
		TSet<const UApparelData *> KitAssets;
		for (const TPair<FName, FClassDefaultKitIDs> &Kit : Pool.GetAllClassDefaultKits())
		{
			for (const FGuid &ID : Kit.Value.Apparel)
			{
				KitIDs.Add(ID);
				const FApparelEntry *Entry = Pool.FindApparelInPool(ID);
				KitAssets.Add(Entry ? Entry->Apparel.Get() : nullptr);
			}
		}
		// S-77: the authored class kits too, as the save records only the kits its members were given
		const TSoftObjectPtr<UClassDefaultLoadoutData> &Table = GetDefault<UTrialRunSubsystem>()->GetClassDefaultLoadouts();
		if (const UClassDefaultLoadoutData *ClassDefaults = Table.IsNull() ? nullptr : Table.LoadSynchronous())
		{
			for (const TPair<ECharacterClass, FClassDefaultLoadout> &Kit : ClassDefaults->Defaults)
			{
				for (const UApparelData *Piece : Kit.Value.Apparel)
				{
					KitAssets.Add(Piece);
				}
			}
		}
		// a copy of a kit asset counts as non-kit only when no other asset exists
		const bool bHasOtherAsset = Pieces.ContainsByPredicate([&KitAssets](const UApparelData *Piece) { return !KitAssets.Contains(Piece); });
		if (const FApparelEntry *Owned = Pool.GetOwnedApparel().FindByPredicate([&](const FApparelEntry &Entry)
			{ return !KitIDs.Contains(Entry.PersistentID) && Pool.GetGearOwner(Entry.PersistentID) == OwnerKey
					 && (!bHasOtherAsset || !KitAssets.Contains(Entry.Apparel.Get())); }))
		{
			return FString::Printf(TEXT("non-kit apparel: %s (%s) already owned"), Owned->Apparel ? *Owned->Apparel->GetDisplayName() : TEXT("?"),
								   *UEnum::GetDisplayValueAsText(Owned->Tier).ToString());
		}
		UApparelData *const *Other = Pieces.FindByPredicate([&KitAssets](const UApparelData *Piece) { return !KitAssets.Contains(Piece); });
		UApparelData *Piece = Other ? *Other : Pieces[0];
		Pool.AddApparelToPool(FApparelEntry::CreateFromApparel(Piece), OwnerKey);
		return FString::Printf(TEXT("non-kit apparel: 1 %s given%s"), *Piece->GetDisplayName(),
							   Other ? TEXT("") : TEXT(" (a copy of a kit asset: no other apparel asset exists)"));
	}

	FString GiveApparel(UPoolSubsystem &Pool, FName OwnerKey)
	{
		const TArray<UApparelData *> Pieces = LoadKind<UApparelData>();
		if (Pieces.IsEmpty())
		{
			return TEXT("apparel: no apparel asset found");
		}
		const FString NonKit = GiveNonKitApparel(Pool, OwnerKey, Pieces);
		const int32 Missing = WoRAgentTestKit::APPAREL_PIECES - Pool.GetOwnedApparel().Num();
		if (Missing <= 0)
		{
			return FString::Printf(TEXT("%s\napparel: %d already owned"), *NonKit, Pool.GetOwnedApparel().Num());
		}
		for (int32 Index = 0; Index < Missing; ++Index)
		{
			Pool.AddApparelToPool(FApparelEntry::CreateFromApparel(Pieces[Index % Pieces.Num()]), OwnerKey);
		}
		return FString::Printf(TEXT("%s\napparel: %d piece(s) given (%d kind(s)), %d owned"), *NonKit, Missing, FMath::Min(Missing, Pieces.Num()),
							   Pool.GetOwnedApparel().Num());
	}

	FString GiveEvolutions(UInventoryComponent &Inventory)
	{
		const TArray<UEvolutionItemData *> Items = LoadKind<UEvolutionItemData>();
		const UEvolutionInventoryComponent *Evolutions = Inventory.GetOwner() ? Inventory.GetOwner()->FindComponentByClass<UEvolutionInventoryComponent>() : nullptr;
		if (!Evolutions || Items.IsEmpty())
		{
			return Items.IsEmpty() ? TEXT("evolution: no evolution asset found") : TEXT("evolution: this pawn has no evolution inventory");
		}
		const int32 Before = Evolutions->CountRunEvolutions();
		// S-58 5b PIE: a save at MAX_EVOLUTION_ITEMS still gets a free (unbonded, unsocketed) evolution to test a swap with
		const bool bPastCap = Before >= InventoryConstants::MAX_EVOLUTION_ITEMS;
		int32 Given = 0;
		for (int32 Index = 0; Index < Items.Num() && Given < WoRAgentTestKit::EVOLUTIONS; ++Index)
		{
			Given += Inventory.AddEvolutionInstance(Items[Index], bPastCap) ? 1 : 0;
		}
		return FString::Printf(TEXT("evolution: %d given, %d owned%s"), Given, Evolutions->CountRunEvolutions(),
							   bPastCap ? *FString::Printf(TEXT(" (past the %d cap: debug only)"), InventoryConstants::MAX_EVOLUTION_ITEMS) : TEXT(""));
	}

	FString LearnSkills(UPoolSubsystem &Pool, FName CharacterKey)
	{
		TArray<FString> Learned;
		for (const UAbilityData *Ability : LoadKind<UAbilityData>(/*bLongestNameFirst=*/true))
		{
			if (Learned.Num() >= WoRAgentTestKit::SKILLS)
			{
				break;
			}
			if (Pool.LearnSkillCopy(CharacterKey, Ability))
			{
				Learned.Add(Ability->Name);
			}
		}
		return Learned.IsEmpty() ? FString(TEXT("skill: none learned (no ability asset the character can still learn, or its skills are not in the store yet)"))
								 : FString::Printf(TEXT("skill: learned %s"), *FString::Join(Learned, TEXT(", ")));
	}

	FString AddMember(UWorld &World, const APawn &Pawn, UPartySessionSubsystem &Session)
	{
		const UParty *Party = Session.GetLocalParty();
		if (Party && Party->GetMemberCount() >= PartyConstants::MAX_PARTY_MEMBERS)
		{
			return FString::Printf(TEXT("member: the party already has %d"), Party->GetMemberCount());
		}
		for (TActorIterator<ACombatCharacter> It(&World); It; ++It)
		{
			const UCharacterDataComponent *DataComponent = It->FindComponentByClass<UCharacterDataComponent>();
			UCharacterData *Data = DataComponent ? DataComponent->CharacterData : nullptr;
			if (Data && It->FindComponentByClass<UPartyInteractionComponent>() && Session.GetMemberSlotByData(Data) == INDEX_NONE &&
				Session.InviteMemberWithData(TSoftClassPtr<ACombatCharacter>(It->GetClass()->GetPathName()), Data))
			{
				return FString::Printf(TEXT("member: %s joined (the character standing in this level)"), *Data->Name);
			}
		}
		if (!Pawn.IsA<ACombatCharacter>())
		{
			return TEXT("member: no recruitable character in this level, and the played character can't lend its body");
		}
		const TSoftClassPtr<ACombatCharacter> BodyClass(Pawn.GetClass()->GetPathName());
		for (UCharacterData *Data : LoadKind<UCharacterData>())
		{
			if (Session.GetMemberSlotByData(Data) == INDEX_NONE && Session.InviteMemberWithData(BodyClass, Data))
			{
				return FString::Printf(TEXT("member: %s joined in the played character's body (no recruitable character in this level)"), *Data->Name);
			}
		}
		return TEXT("member: nobody could join");
	}

	FAutoConsoleCommandWithWorldAndArgs GGiveTestKitCmd(
		TEXT("wor.Debug.GiveTestKit"),
		TEXT("DEBUG (B-573): test setup for agent play, found by kind (no asset path). [apparel] [adapters] [evolution] [skill] [member] [weapons] [potions]; "
			 "no argument gives all. Hub only."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
			[](const TArray<FString> &Args, UWorld *World)
			{
				const FString Report = WoRAgentTestKit::GiveTestKit(World, Args);
				UE_LOG(LogWoR, Log, TEXT("[GiveTestKit]\n%s"), *Report);
				if (GEngine)
				{
					GEngine->AddOnScreenDebugMessage(-1, TEST_KIT_SCREEN_SECONDS, FColor::Cyan, Report);
				}
			}));

	// S-85b: an exact object path or asset name, else the one asset whose name contains it
	const USkillDataBase *FindSkill(const FString &Asked, FString &OutWhyNot)
	{
		// a bare name is not a path for FindObject; the registry below matches names
		const USkillDataBase *ByPath = Asked.Contains(TEXT("/")) ? FindObject<USkillDataBase>(nullptr, *Asked) : nullptr;
		if (ByPath)
		{
			return ByPath;
		}
		TArray<FAssetData> Found;
		IAssetRegistry::GetChecked().GetAssetsByClass(USkillDataBase::StaticClass()->GetClassPathName(), Found, /*bSearchSubClasses=*/true);
		TArray<const FAssetData *> Partial;
		for (const FAssetData &Asset : Found)
		{
			const FString Name = Asset.AssetName.ToString();
			if (Name.Equals(Asked, ESearchCase::IgnoreCase) || Asset.GetObjectPathString().Equals(Asked, ESearchCase::IgnoreCase))
			{
				return Cast<USkillDataBase>(Asset.GetAsset());
			}
			if (Name.Contains(Asked))
			{
				Partial.Add(&Asset);
			}
		}
		if (Partial.Num() == 1)
		{
			return Cast<USkillDataBase>(Partial[0]->GetAsset());
		}
		TArray<FString> Names;
		for (const FAssetData *Asset : Partial)
		{
			Names.Add(Asset->AssetName.ToString());
		}
		OutWhyNot = Partial.IsEmpty() ? FString::Printf(TEXT("no skill asset named '%s'"), *Asked)
									  : FString::Printf(TEXT("'%s' matches %d skills: %s"), *Asked, Partial.Num(), *FString::Join(Names, TEXT(", ")));
		return nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs GLearnSkillCmd(
		TEXT("wor.Debug.LearnSkill"),
		TEXT("DEBUG (S-85b): wor.Debug.LearnSkill <member name or slot> <skill asset name, part of it, or path>: that party member learns its own copy. "
			 "In a run it is a run skill (lost at the run's end, Q-523)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
			[](const TArray<FString> &Args, UWorld *World)
			{
				const FString Report = WoRAgentTestKit::LearnSkill(World, Args);
				UE_LOG(LogWoR, Log, TEXT("[LearnSkill] %s"), *Report);
				if (GEngine)
				{
					GEngine->AddOnScreenDebugMessage(-1, TEST_KIT_SCREEN_SECONDS, FColor::Cyan, Report);
				}
			}));
}

FString WoRAgentTestKit::LearnSkill(UWorld *World, const TArray<FString> &Args)
{
	if (Args.Num() < 2)
	{
		return TEXT("usage: wor.Debug.LearnSkill <member name or slot> <skill asset name, part of it, or path>");
	}
	UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	UPoolSubsystem *Pool = GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr;
	const UPartySessionSubsystem *Session = GameInstance ? GameInstance->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	const UParty *Party = Session ? Session->GetLocalParty() : nullptr;
	if (!Pool || !Party)
	{
		return TEXT("no party and pool here");
	}
	if (World->GetNetMode() == NM_Client)
	{
		return TEXT("only the host can teach a skill");
	}
	const FPartyMember *Member = Args[0].IsNumeric() && Party->Members.IsValidIndex(FCString::Atoi(*Args[0])) ? &Party->Members[FCString::Atoi(*Args[0])] : nullptr;
	for (int32 Index = 0; !Member && Index < Party->Members.Num(); ++Index)
	{
		const UCharacterData *Data = Party->Members[Index].CharacterData;
		Member = Data && Data->Name.Equals(Args[0], ESearchCase::IgnoreCase) ? &Party->Members[Index] : nullptr;
	}
	if (!Member)
	{
		return FString::Printf(TEXT("no party member '%s' (a name or a slot 0..%d)"), *Args[0], Party->Members.Num() - 1);
	}
	FString WhyNot;
	const USkillDataBase *Skill = FindSkill(Args[1], WhyNot);
	if (!Skill)
	{
		return WhyNot;
	}
	const FName Key = UPoolSubsystem::GetCharacterKey(*Member);
	const bool bLearned = Pool->LearnSkillCopy(Key, Skill);
	return bLearned ? FString::Printf(TEXT("%s learned %s"), *Key.ToString(), *GetNameSafe(Skill))
					: FString::Printf(TEXT("%s can't learn %s (already known, its list is full, or its skills are not in the store yet)"),
									  *Key.ToString(), *GetNameSafe(Skill));
}

FString WoRAgentTestKit::GivePotions(UPoolSubsystem &Pool, FName CharacterKey)
{
	int32 Given = 0;
	for (const ECrystalType Kind : {ECrystalType::HealthPotion, ECrystalType::EnergyPotion})
	{
		const FCrystalId Potion(Kind, EItemTier::F_Tier);
		const int32 Missing = POTIONS_OF_EACH - Pool.GetCarriedCount(CharacterKey, Potion);
		if (Missing > 0)
		{
			Pool.CarryOrStore(CharacterKey, Potion, Missing);
			Given += Missing;
		}
	}
	return FString::Printf(TEXT("potions: %d given, %d Health and %d Energy carried"), Given,
						   Pool.GetCarriedCount(CharacterKey, FCrystalId(ECrystalType::HealthPotion, EItemTier::F_Tier)),
						   Pool.GetCarriedCount(CharacterKey, FCrystalId(ECrystalType::EnergyPotion, EItemTier::F_Tier)));
}

int32 WoRAgentTestKit::GiveRings(UInventoryComponent &Inventory, const TArray<URingData *> &Rings)
{
	int32 Given = 0;
	int32 RefusedInARow = 0;
	// D-250
	for (int32 Index = 0; RefusedInARow < Rings.Num() && Inventory.Rings.Num() < ADAPTERS; ++Index)
	{
		const bool bAdded = Inventory.AddRing(Rings[Index % Rings.Num()]);
		Given += bAdded ? 1 : 0;
		RefusedInARow = bAdded ? 0 : RefusedInARow + 1;
	}
	return Given;
}

FString WoRAgentTestKit::GiveTestKit(UWorld *World, const TArray<FString> &Parts)
{
	const APlayerController *PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn *Pawn = PC ? PC->GetPawn() : nullptr;
	UInventoryComponent *Inventory = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
	const UCharacterDataComponent *DataComponent = Pawn ? Pawn->FindComponentByClass<UCharacterDataComponent>() : nullptr;
	UGameInstance *GameInstance = World ? World->GetGameInstance() : nullptr;
	UPoolSubsystem *Pool = GameInstance ? GameInstance->GetSubsystem<UPoolSubsystem>() : nullptr;
	UPartySessionSubsystem *Session = GameInstance ? GameInstance->GetSubsystem<UPartySessionSubsystem>() : nullptr;
	if (!Inventory || !DataComponent || !Pool || !Session)
	{
		return TEXT("no played character with an inventory, a pool and a party here");
	}
	if (World->GetNetMode() == NM_Client)
	{
		return TEXT("only the host can give the test kit");
	}
	if (Pool->IsRunLayerActive())
	{
		return TEXT("a run is open: gear given now would be run-only; use it in the hub");
	}

	const auto Wants = [&Parts](const TCHAR *Part)
	{
		return Parts.IsEmpty() || Parts.ContainsByPredicate([Part](const FString &Asked) { return Asked.Equals(Part, ESearchCase::IgnoreCase); });
	};
	const FName CharacterKey = UPoolSubsystem::GetCharacterKey(DataComponent);
	TArray<FString> Lines;
	if (Wants(TEXT("weapons")))
	{
		Lines.Add(Inventory->Weapons.Num() < static_cast<int32>(UE_ARRAY_COUNT(WoRGiveTestWeapons::TEST_WEAPONS))
					  ? FString::Printf(TEXT("weapons: %s"), *WoRGiveTestWeapons::GiveTestWeapons(World))
					  : FString::Printf(TEXT("weapons: %d already owned"), Inventory->Weapons.Num()));
	}
	if (Wants(TEXT("adapters")))
	{
		Lines.Add(FString::Printf(TEXT("adapters: %d given, %d owned"), GiveRings(*Inventory, LoadKind<URingData>()), Inventory->Rings.Num()));
	}
	if (Wants(TEXT("apparel")))
	{
		Lines.Add(GiveApparel(*Pool, CharacterKey));
	}
	if (Wants(TEXT("evolution")))
	{
		Lines.Add(GiveEvolutions(*Inventory));
	}
	if (Wants(TEXT("skill")))
	{
		Lines.Add(LearnSkills(*Pool, CharacterKey));
	}
	if (Wants(TEXT("member")))
	{
		Lines.Add(AddMember(*World, *Pawn, *Session));
	}
	if (Wants(TEXT("potions")))
	{
		Lines.Add(GivePotions(*Pool, CharacterKey));
	}
	if (Lines.IsEmpty())
	{
		return TEXT("nothing asked: apparel | adapters | evolution | skill | member | weapons | potions (or no argument for all)");
	}
	return FString::Join(Lines, TEXT("\n"));
}

#endif
