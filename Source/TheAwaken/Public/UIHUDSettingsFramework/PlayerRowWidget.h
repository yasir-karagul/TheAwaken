#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "PlayerRowWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_PlayerRowAction, const FString&, identityId);

// One player in the server lobby (host view). GUIDE CHOICE, PROPOSED (D-79). It binds no widgets: the Blueprint child owns
// Txt_PlayerName, Btn_Remove and Btn_Ban. setPlayer hands the child the name and whether the buttons may show.
// Parent for W_PlayerRow (or WB_PlayerRow, whichever the lobby uses): both are user widgets.
UCLASS(Abstract)
class THEAWAKEN_API UPlayerRowWidget : public UCommonUserWidget{
    GENERATED_BODY()

public:
    // Called by the lobby right after the row is created.
    void setPlayer(const FString& newIdentityId, const FText& displayName, bool canModerate);

    // The Blueprint child sets Txt_PlayerName to displayName and shows Btn_Remove and Btn_Ban only when canModerate is true
    // (the host's own row has no Remove and no Ban).
    UFUNCTION(BlueprintImplementableEvent, Category="PlayerRow")
    void onPlayerSet(const FText& displayName, bool canModerate);

    // Btn_Remove and Btn_Ban call these from their OnButtonBaseClicked.
    UFUNCTION(BlueprintCallable, Category="PlayerRow")
    void requestRemove();

    UFUNCTION(BlueprintCallable, Category="PlayerRow")
    void requestBan();

    UFUNCTION(BlueprintPure, Category="PlayerRow")
    FString getIdentityId() const{ return identityId; }

    // The lobby listens to both. They carry the identity id of this row.
    UPROPERTY(BlueprintAssignable, Category="PlayerRow")
    FD_PlayerRowAction onRemoveRequested;

    UPROPERTY(BlueprintAssignable, Category="PlayerRow")
    FD_PlayerRowAction onBanRequested;

private:
    FString identityId;
};
