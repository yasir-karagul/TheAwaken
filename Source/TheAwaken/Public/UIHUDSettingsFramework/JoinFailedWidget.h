#pragma once

#include "CoreMinimal.h"
#include "UIHUDSettingsFramework/ScreenBaseWidget.h"
#include "JoinFailedWidget.generated.h"

// The join-failed screen (UI.Screen.JoinFailed). When it opens, it asks ULocalUIManager for the refusal reason
// of the join that just failed, turns it into text through DT_ReasonText, and hands the text to the Blueprint
// child. It binds no widgets: the Blueprint child owns Txt_Reason and Btn_Dismiss.
UCLASS(Abstract)
class THEAWAKEN_API UJoinFailedWidget : public UScreenBaseWidget{
    GENERATED_BODY()

public:
    // Raised each time the screen opens. The Blueprint child sets Txt_Reason to reasonText.
    UFUNCTION(BlueprintImplementableEvent, Category="JoinFailed")
    void onReasonKnown(const FText& reasonText);

protected:
    virtual void NativeOnActivated() override;
};
