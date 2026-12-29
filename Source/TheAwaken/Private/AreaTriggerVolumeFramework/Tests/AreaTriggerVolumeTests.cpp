// Private/AreaTriggerVolumeFramework/Tests/AreaTriggerVolumeTests.cpp
// Doc B15 guide, "Testing and troubleshooting": the editor checks of the list. The play checks are in CoopTests/AreaTriggerCoopTests.cpp.
//
//   Awaken.AreaTrigger.Validation   a correct volume passes; each of the listed mistakes fails with its own message; the placed volumes pass
//   Awaken.AreaTrigger.CopyPaste    a pasted and a duplicated volume get their own triggerId and keep everything else
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AreaTriggerVolumeFramework/AreaTriggerVolume.h"
#include "Editor.h"
#include "Editor/UnrealEdEngine.h"
#include "Engine/Selection.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Misc/DataValidation.h"
#include "UnrealEdGlobals.h"

// Everything sits inside this namespace, so a unity build never mixes these helpers with another test file's.
namespace AwakenAreaTriggerTests{
    const TCHAR* const testMap = TEXT("/Game/Awaken/Tests/TestMap_AreaTrigger");

    // An empty world of its own, so the broken volumes never touch a real level.
    class FScratchWorld{
    public:
        FScratchWorld(){
            world = UWorld::CreateWorld(EWorldType::EditorPreview, false);
        }
        ~FScratchWorld(){
            world->DestroyWorld(false);
        }
        AAreaTriggerVolume* add(E_TriggerKind kind, const TCHAR* unlockTag, const TCHAR* prerequisite = nullptr) const{
            AAreaTriggerVolume* volume = world->SpawnActor<AAreaTriggerVolume>();
            volume->kind = kind;
            volume->unlockTag = unlockTag != nullptr ? FGameplayTag::RequestGameplayTag(FName(unlockTag), false) : FGameplayTag();
            if(prerequisite != nullptr){
                volume->prerequisiteTags.AddTag(FGameplayTag::RequestGameplayTag(FName(prerequisite), false));
            }
            return volume;
        }
    private:
        UWorld* world = nullptr;
    };

    FString errorsOf(const AAreaTriggerVolume& volume, EDataValidationResult& result){
        FDataValidationContext context;
        result = volume.IsDataValid(context);
        TArray<FText> warnings;
        TArray<FText> errors;
        context.SplitIssues(warnings, errors);
        TArray<FString> texts;
        for(const FText& error : errors){
            texts.Add(error.ToString());
        }
        return FString::Join(texts, TEXT(" | "));
    }

    void expectValid(FAutomationTestBase& test, const FString& what, const AAreaTriggerVolume& volume){
        EDataValidationResult result = EDataValidationResult::NotValidated;
        const FString errors = errorsOf(volume, result);
        test.TestTrue(FString::Printf(TEXT("%s passes (errors: %s)"), *what, *errors), result == EDataValidationResult::Valid && errors.IsEmpty());
    }

    void expectInvalid(FAutomationTestBase& test, const FString& what, const AAreaTriggerVolume& volume, const FString& message){
        EDataValidationResult result = EDataValidationResult::NotValidated;
        const FString errors = errorsOf(volume, result);
        test.TestTrue(FString::Printf(TEXT("%s fails with \"%s\" (errors: %s)"), *what, *message, *errors), result == EDataValidationResult::Invalid && errors.Contains(message));
    }

    UWorld* openTestMap(FAutomationTestBase& test){
        const UWorld* open = GEditor->GetEditorWorldContext().World();
        if((open == nullptr || open->GetOutermost()->GetName() != testMap) && !FEditorFileUtils::LoadMap(testMap)){
            test.AddError(FString::Printf(TEXT("Could not open %s"), testMap));
            return nullptr;
        }
        return GEditor->GetEditorWorldContext().World();
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAreaTriggerValidationTest, "Awaken.AreaTrigger.Validation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
    bool FAreaTriggerValidationTest::RunTest(const FString&){
        const TCHAR* const cave = TEXT("Progression.Discovery.Location.TestCave");
        const TCHAR* const part1 = TEXT("Progression.Story.Part1");
        const TCHAR* const part2 = TEXT("Progression.Story.Part2");
        const TCHAR* const complete = TEXT("Progression.Story.Complete");
        for(const TCHAR* tagName : {cave, part1, part2, complete}){
            if(!TestTrue(FString::Printf(TEXT("the tag %s exists"), tagName), FGameplayTag::RequestGameplayTag(FName(tagName), false).IsValid())){
                return false;
            }
        }

        {
            const FScratchWorld scratch;
            expectValid(*this, TEXT("a Discovery volume"), *scratch.add(E_TriggerKind::Discovery, cave));
            expectValid(*this, TEXT("the first story part without a prerequisite"), *scratch.add(E_TriggerKind::Story, part1));
            expectValid(*this, TEXT("Part 2 with Part 1 listed"), *scratch.add(E_TriggerKind::Story, part2, part1));

            AAreaTriggerVolume* noId = scratch.add(E_TriggerKind::Discovery, cave);
            noId->triggerId.Invalidate();
            expectInvalid(*this, TEXT("an empty triggerId"), *noId, TEXT("has an empty triggerId"));

            const AAreaTriggerVolume* first = scratch.add(E_TriggerKind::Discovery, cave);
            AAreaTriggerVolume* second = scratch.add(E_TriggerKind::Discovery, cave);
            second->triggerId = first->triggerId;
            expectInvalid(*this, TEXT("the first of two volumes with the same triggerId"), *first, TEXT("has the same triggerId as"));
            expectInvalid(*this, TEXT("the second of two volumes with the same triggerId"), *second, TEXT("has the same triggerId as"));

            expectInvalid(*this, TEXT("kind Story on a Discovery tag"), *scratch.add(E_TriggerKind::Story, cave), TEXT("has kind Story but its unlockTag is not below Progression.Story"));
            expectInvalid(*this, TEXT("kind Discovery on a Story tag"), *scratch.add(E_TriggerKind::Discovery, part1), TEXT("so its kind must be Story"));
            expectInvalid(*this, TEXT("Part 2 without Part 1 listed"), *scratch.add(E_TriggerKind::Story, part2), TEXT("must list prerequisite 'Progression.Story.Part1'"));
            expectInvalid(*this, TEXT("Part 1 with a prerequisite listed"), *scratch.add(E_TriggerKind::Story, part1, part2), TEXT("must list no prerequisites"));
            expectInvalid(*this, TEXT("a volume with no unlockTag"), *scratch.add(E_TriggerKind::Discovery, nullptr), TEXT("has no unlockTag"));
            expectInvalid(*this, TEXT("a volume that targets Story.Complete"), *scratch.add(E_TriggerKind::Story, complete), TEXT("targets Progression.Story.Complete"));
        }

        UWorld* world = openTestMap(*this);
        if(world == nullptr){
            return false;
        }
        int32 placed = 0;
        for(TActorIterator<AAreaTriggerVolume> it(world); it; ++it){
            expectValid(*this, it->GetActorLabel(), **it);
            placed++;
        }
        TestTrue(FString::Printf(TEXT("the test map has its volumes (%d)"), placed), placed >= 5);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAreaTriggerCopyPasteTest, "Awaken.AreaTrigger.CopyPaste", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
    bool FAreaTriggerCopyPasteTest::RunTest(const FString&){
        UWorld* world = openTestMap(*this);
        if(world == nullptr || !TestNotNull(TEXT("the editor"), GUnrealEd)){
            return false;
        }
        AAreaTriggerVolume* source = nullptr;
        for(TActorIterator<AAreaTriggerVolume> it(world); it; ++it){
            if(!it->prerequisiteTags.IsEmpty()){
                source = *it;   // one with every field filled
                break;
            }
        }
        if(!TestNotNull(TEXT("a placed volume with a prerequisite"), source)){
            return false;
        }
        const bool wasDirty = world->GetOutermost()->IsDirty();
        const FGuid sourceId = source->triggerId;
        TArray<AAreaTriggerVolume*> copies;
        auto selectedVolume = [source](){
            AAreaTriggerVolume* found = GEditor->GetSelectedActors()->GetTop<AAreaTriggerVolume>();
            return found != source ? found : nullptr;
        };
        auto selectSource = [source](){
            GEditor->SelectNone(false, true);
            GEditor->SelectActor(source, true, false);
        };

        selectSource();
        FString clipboard;   // not the real clipboard
        GUnrealEd->edactCopySelected(world, &clipboard);
        GUnrealEd->edactPasteSelected(world, false, false, false, &clipboard);
        copies.Add(selectedVolume());
        selectSource();
        GUnrealEd->edactDuplicateSelected(source->GetLevel(), false);   // Ctrl+D and Alt+drag
        copies.Add(selectedVolume());

        const TCHAR* const names[] = {TEXT("the pasted volume"), TEXT("the duplicated volume")};
        for(int32 index = 0; index < copies.Num(); index++){
            const AAreaTriggerVolume* copy = copies[index];
            if(!TestNotNull(names[index], copy)){
                continue;
            }
            TestTrue(FString::Printf(TEXT("%s has its own triggerId"), names[index]), copy->triggerId.IsValid() && copy->triggerId != sourceId);
            TestTrue(FString::Printf(TEXT("%s keeps the other fields"), names[index]), copy->kind == source->kind && copy->unlockTag == source->unlockTag && copy->prerequisiteTags == source->prerequisiteTags);
            TestTrue(FString::Printf(TEXT("%s keeps the shape"), names[index]), copy->GetComponentsBoundingBox(true).GetSize().Equals(source->GetComponentsBoundingBox(true).GetSize(), 1.0));
            expectValid(*this, names[index], *copy);
        }
        TestTrue(TEXT("the two copies differ from each other"), copies[0] == nullptr || copies[1] == nullptr || copies[0]->triggerId != copies[1]->triggerId);
        TestTrue(TEXT("the source keeps its triggerId"), source->triggerId == sourceId);

        GEditor->SelectNone(false, true);
        for(AAreaTriggerVolume* copy : copies){
            if(copy != nullptr){
                world->EditorDestroyActor(copy, false);
            }
        }
        world->GetOutermost()->SetDirtyFlag(wasDirty);
        return true;
    }
}

#endif
