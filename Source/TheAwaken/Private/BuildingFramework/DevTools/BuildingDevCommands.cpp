// Doc B01 guide BU14.1: the Awaken.Build.* dev commands (Doc B22 3.2, 3.4). Host only, compiled out of Shipping.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "BuildingFramework/BFL_BuildingValidation.h"
#include "BuildingFramework/BlueprintSiteActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/03Interfaces/BPI_Buildable.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"

namespace BuildingDevCommands{
namespace{
    bool isPlayerArgument(const FString& argument){
        return argument.Len() > 1 && argument.StartsWith(TEXT("p"), ESearchCase::CaseSensitive) && argument.Mid(1).IsNumeric();
    }

    APlayerState* resolvePlayer(UWorld* world, const TArray<FString>& arguments){
        if(world == nullptr || !UBFL_Inventory::isServerWorld(world)){
            BUILD_LOG(Warning, world, "Host command: refused on a client");
            return nullptr;
        }
        int32 playerIndex = 0;
        for(const FString& argument : arguments){
            if(isPlayerArgument(argument)){
                playerIndex = FCString::Atoi(*argument.Mid(1));
            }
        }
        const AGameStateBase* gameState = world->GetGameState();
        if(gameState == nullptr || !gameState->PlayerArray.IsValidIndex(playerIndex)){
            BUILD_LOG(Warning, world, "No player %d", playerIndex);
            return nullptr;
        }
        return gameState->PlayerArray[playerIndex];
    }

    TArray<FString> plainArguments(const TArray<FString>& arguments){
        TArray<FString> plain;
        for(const FString& argument : arguments){
            if(!isPlayerArgument(argument)){
                plain.Add(argument);
            }
        }
        return plain;
    }

    // Where the player looks, from the host's view of the pawn (dev only; the real preview uses Doc B04's camera).
    bool aimPoint(APlayerState* player, FVector& outPoint, AActor** outHitActor = nullptr){
        const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
        if(pawn == nullptr){
            return false;
        }
        const FVector eye = pawn->GetPawnViewLocation();
        const FVector end = eye + pawn->GetBaseAimRotation().Vector() * 800.0f;
        FHitResult hit;
        FCollisionQueryParams params(SCENE_QUERY_STAT(BuildingDevAim), false, pawn);
        const bool hasHit = pawn->GetWorld()->LineTraceSingleByChannel(hit, eye, end, ECC_Visibility, params);
        outPoint = hasHit ? hit.ImpactPoint : end;
        if(outHitActor != nullptr){
            *outHitActor = hasHit ? hit.GetActor() : nullptr;
        }
        return true;
    }

    FGuid parseId(const FString& text){
        FGuid id;
        FGuid::Parse(text, id);
        return id;
    }

    void cmdPlace(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        FVector point;
        if(player == nullptr || building == nullptr || plain.Num() == 0 || !aimPoint(player, point)){
            BUILD_LOG(Warning, world, "Usage: Awaken.Build.Place pieceId [free] [pN]");
            return;
        }
        const UDA_BuildingPieceDefinition* definition = building->getPieceDefinition(FName(*plain[0]));
        FS_BuildPlacementRequest request;
        request.definitionId = FName(*plain[0]);
        if(definition != nullptr){
            point.Z -= definition->supportBounds.Min.Z;
        }
        request.proposedTransform = FTransform(FRotator(0.0f, player->GetPawn()->GetActorRotation().Yaw, 0.0f), point);
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        options.skipCost = plain.Contains(TEXT("free"));
        options.skipUnlock = options.skipCost;
        FGuid pieceId;
        const FS_BuildValidationResult result = building->requestPlacePiece(player, request, pieceId, options);
        BUILD_LOG(Log, world, "Place %s: %s %s", *plain[0], result.isValid ? TEXT("placed") : TEXT("refused"), result.isValid ? *pieceId.ToString() : *result.failReasonTag.ToString());
    }

    void cmdList(const TArray<FString>& arguments, UWorld* world){
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const UBuildingRegistryCarrierComponent* carrier = building != nullptr ? building->getCarrier() : nullptr;
        if(carrier == nullptr || resolvePlayer(world, arguments) == nullptr){
            return;
        }
        BUILD_LOG(Log, world, "%d piece(s), %d site(s), %d line(s):", carrier->pieces.Num(), carrier->sites.Num(), carrier->lines.Num());
        for(const TPair<FGuid, FS_PieceSaveRecord>& piece : carrier->pieces){
            BUILD_LOG(Log, world, "   #%lld %s %s score %.1f durability %.1f%s%s", piece.Value.placementNumber, *piece.Value.definitionId.ToString(), *piece.Key.ToString(),
                building->getIntegrityScore(piece.Key), piece.Value.currentDurability, piece.Value.isAnchor ? TEXT(" ANCHOR") : TEXT(""), piece.Value.builtFromBlueprint ? TEXT(" blueprint") : TEXT(""));
        }
    }

    FGuid pieceFromArgumentsOrAim(UWorld* world, APlayerState* player, const TArray<FString>& plain){
        if(plain.Num() > 0){
            return parseId(plain[0]);
        }
        FVector point;
        AActor* hitActor = nullptr;
        aimPoint(player, point, &hitActor);
        const ABuildingPieceActor* piece = Cast<ABuildingPieceActor>(hitActor);
        return piece != nullptr ? piece->getPieceId() : FGuid();
    }

    void cmdDemolish(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        if(player == nullptr || building == nullptr){
            return;
        }
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        const FS_BuildCommandResult result = building->requestDemolishPiece(player, pieceFromArgumentsOrAim(world, player, plainArguments(arguments)), options);
        BUILD_LOG(Log, world, "Demolish: %s", result.succeeded() ? *FString::Printf(TEXT("refunded %d"), result.quantity) : *result.failReasonTag.ToString());
    }

    void cmdCollapse(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        if(player == nullptr || building == nullptr || plain.Num() == 0){
            BUILD_LOG(Warning, world, "Usage: Awaken.Build.Collapse pieceId");
            return;
        }
        const int32 before = building->getPieceCount();
        building->removePiece(parseId(plain[0]), E_PieceRemovalReason::Removed, UBuildingSubsystem::getCharacterIdOf(player));
        building->flushIntegrity();
        BUILD_LOG(Log, world, "Collapse: removed, %d more piece(s) fell", FMath::Max(0, before - building->getPieceCount() - 1));
    }

    void cmdDamage(const TArray<FString>& arguments, UWorld* world){
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        if(resolvePlayer(world, arguments) == nullptr || building == nullptr || plain.Num() < 2){
            BUILD_LOG(Warning, world, "Usage: Awaken.Build.Damage pieceId amount");
            return;
        }
        if(ABuildingPieceActor* actor = building->findPieceActor(parseId(plain[0]))){
            IBPI_Buildable::Execute_applyDamage(actor, FCString::Atof(*plain[1]), FGameplayTag());
        }
    }

    ABlueprintSiteActor* nearestSite(UWorld* world, const FVector& from){
        ABlueprintSiteActor* best = nullptr;
        for(TActorIterator<ABlueprintSiteActor> iterator(world); iterator; ++iterator){
            if(best == nullptr || FVector::DistSquared(iterator->GetActorLocation(), from) < FVector::DistSquared(best->GetActorLocation(), from)){
                best = *iterator;
            }
        }
        return best;
    }

    void cmdSpawnSite(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        FVector point;
        if(player == nullptr || building == nullptr || plain.Num() == 0 || !aimPoint(player, point)){
            BUILD_LOG(Warning, world, "Usage: Awaken.Build.SpawnSite blueprintId [free]");
            return;
        }
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        options.skipUnlock = plain.Contains(TEXT("free"));
        const FTransform transform(FRotator(0.0f, player->GetPawn()->GetActorRotation().Yaw, 0.0f), point);
        // A prebuilt line (3.13) gets its second end len metres ahead (len=10 by default).
        float lengthMeters = 10.0f;
        for(const FString& argument : plain){
            if(argument.StartsWith(TEXT("len="))){
                lengthMeters = FCString::Atof(*argument.Mid(4));
            }
        }
        const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(world);
        const UDA_BlueprintDefinition* blueprint = catalog != nullptr ? catalog->getBlueprint(FName(*plain[0])) : nullptr;
        const bool isLine = blueprint != nullptr && blueprint->isLine;
        FTransform second = transform;
        second.AddToTranslation(transform.GetRotation().GetForwardVector() * lengthMeters * 100.0f);
        const FS_BuildCommandResult result = building->requestPlaceBlueprint(player, FName(*plain[0]), transform, isLine, second, options);
        BUILD_LOG(Log, world, "SpawnSite: %s", result.succeeded() ? *result.id.ToString() : *result.failReasonTag.ToString());
    }

    void cmdCompleteBlueprint(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        if(player == nullptr || building == nullptr || player->GetPawn() == nullptr){
            return;
        }
        FGuid siteId = plain.Num() > 0 ? parseId(plain[0]) : FGuid();
        if(!siteId.IsValid()){
            if(const ABlueprintSiteActor* site = nearestSite(world, player->GetPawn()->GetActorLocation())){
                siteId = site->getSiteId();
            }
        }
        building->completeBlueprint(siteId, player);
        BUILD_LOG(Log, world, "CompleteBlueprint %s done", *siteId.ToString());
    }

    void cmdDeposit(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        if(player == nullptr || building == nullptr || player->GetPawn() == nullptr){
            return;
        }
        const ABlueprintSiteActor* site = nearestSite(world, player->GetPawn()->GetActorLocation());
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        const FS_BuildCommandResult result = building->depositToBlueprint(player, site != nullptr ? site->getSiteId() : FGuid(), NAME_None, options);
        BUILD_LOG(Log, world, "Deposit: %s", result.succeeded() ? *FString::Printf(TEXT("%d unit(s)"), result.quantity) : *result.failReasonTag.ToString());
    }

    void cmdTotals(const TArray<FString>& arguments, UWorld* world){
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        if(building == nullptr){
            return;
        }
        for(const FS_BuildMaterialCost& line : building->getTotalRemainingMaterials()){
            BUILD_LOG(Log, world, "   still needed: %s x%d", *line.itemId.ToString(), line.quantity);
        }
    }

    void cmdLight(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        if(player == nullptr || building == nullptr || plain.Num() < 2){
            BUILD_LOG(Warning, world, "Usage: Awaken.Build.Light pieceId on|off|refuel");
            return;
        }
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        const FGuid pieceId = parseId(plain[0]);
        const FS_BuildCommandResult result = plain[1] == TEXT("refuel") ? building->refuelLight(player, pieceId, options) : building->setLightLit(player, pieceId, plain[1] == TEXT("on"), options);
        BUILD_LOG(Log, world, "Light: %s, fuel %.0f", result.succeeded() ? TEXT("ok") : *result.failReasonTag.ToString(), building->getFuelRemaining(pieceId));
    }

    void cmdValidate(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> errors;
        const int32 count = UBFL_BuildingValidation::validateCatalog(world, errors);
        BUILD_LOG(Log, world, "Building data check: %d error(s)", count);
    }

    FAutoConsoleCommandWithWorldAndArgs placeCommand(TEXT("Awaken.Build.Place"), TEXT("pieceId [free] [pN]: place at the aim"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdPlace));
    FAutoConsoleCommandWithWorldAndArgs listCommand(TEXT("Awaken.Build.List"), TEXT("every piece, site and line"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdList));
    FAutoConsoleCommandWithWorldAndArgs demolishCommand(TEXT("Awaken.Build.Demolish"), TEXT("[pieceId]: demolish (aimed piece by default)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdDemolish));
    FAutoConsoleCommandWithWorldAndArgs collapseCommand(TEXT("Awaken.Build.Collapse"), TEXT("pieceId: remove with no refund to check support (B22)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdCollapse));
    FAutoConsoleCommandWithWorldAndArgs damageCommand(TEXT("Awaken.Build.Damage"), TEXT("pieceId amount"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdDamage));
    FAutoConsoleCommandWithWorldAndArgs spawnSiteCommand(TEXT("Awaken.Build.SpawnSite"), TEXT("blueprintId [free]: place a site at the aim"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdSpawnSite));
    FAutoConsoleCommandWithWorldAndArgs completeCommand(TEXT("Awaken.Build.CompleteBlueprint"), TEXT("[siteId]: finish a site without materials (B22)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdCompleteBlueprint));
    FAutoConsoleCommandWithWorldAndArgs depositCommand(TEXT("Awaken.Build.Deposit"), TEXT("one deposit press into the nearest site"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdDeposit));
    FAutoConsoleCommandWithWorldAndArgs totalsCommand(TEXT("Awaken.Build.Totals"), TEXT("materials still needed by every unfinished blueprint"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdTotals));
    FAutoConsoleCommandWithWorldAndArgs lightCommand(TEXT("Awaken.Build.Light"), TEXT("pieceId on|off|refuel"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdLight));
    FAutoConsoleCommandWithWorldAndArgs validateCommand(TEXT("Awaken.Build.Validate"), TEXT("the Building data checks"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdValidate));
}
}

#endif
