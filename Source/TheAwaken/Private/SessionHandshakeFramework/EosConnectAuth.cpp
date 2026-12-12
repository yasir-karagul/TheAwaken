#include "EosConnectAuth.h"
#include "SessionHandshakeFramework/SessionHandshakeSubsystem.h"   // LogAwakenHandshake
#include "SessionHandshakeFramework/AwakenHandshakeSettings.h"
#include "Async/Async.h"

FS_PlatformAuthPolicy AwakenEosAuth::makeHostPolicy(){
    const UAwakenHandshakeSettings* settings = UAwakenHandshakeSettings::get();
    FS_PlatformAuthPolicy policy;
    policy.allowedStores = settings->allowedGuestStores;
    policy.allowedClientIds = settings->allowedEosClientIds;
    policy.expectedDeploymentId = !settings->eosDeploymentId.IsEmpty() ? settings->eosDeploymentId : getLocalDeploymentId();
    return policy;
}

#if AWAKEN_WITH_EOS
#include "IEOSSDKManager.h"
#include "EOSShared.h"
#include "eos_sdk.h"
#include "eos_auth.h"
#include "eos_connect.h"
#endif

namespace{
    /** Every SDK callback ends here, so callers always hear back on the game thread (the handshake ensures it). */
    void runOnGameThread(TFunction<void()> work){
        if(IsInGameThread()){
            work();
            return;
        }
        AsyncTask(ENamedThreads::GameThread, MoveTemp(work));
    }
}

#if AWAKEN_WITH_EOS

namespace{
    EOS_HPlatform getPlatform(){
        IEOSSDKManager* manager = IEOSSDKManager::Get();
        if(manager == nullptr || !manager->IsInitialized()){
            return nullptr;
        }
        // OnlineSubsystemEOS creates one platform for the game. A second one (a plugin of its own) would come after it.
        const TArray<IEOSPlatformHandlePtr> platforms = manager->GetActivePlatforms();
        for(const IEOSPlatformHandlePtr& platform : platforms){
            if(platform.IsValid() && static_cast<EOS_HPlatform>(*platform) != nullptr){
                return *platform;
            }
        }
        return nullptr;
    }

    EOS_HConnect getConnect(){
        const EOS_HPlatform platform = getPlatform();
        return platform != nullptr ? EOS_Platform_GetConnectInterface(platform) : nullptr;
    }

    EOS_ProductUserId getLocalUser(EOS_HConnect connect){
        if(connect == nullptr || EOS_Connect_GetLoggedInUsersCount(connect) < 1){
            return nullptr;
        }
        const EOS_ProductUserId user = EOS_Connect_GetLoggedInUserByIndex(connect, 0);
        if(user == nullptr || EOS_Connect_GetLoginStatus(connect, user) != EOS_ELoginStatus::EOS_LS_LoggedIn){
            return nullptr;
        }
        return user;
    }

    FString utf8OrEmpty(const char* text){
        return text != nullptr ? FString(UTF8_TO_TCHAR(text)) : FString();
    }

    E_StoreKind storeFromAccountType(EOS_EExternalAccountType type){
        switch(type){
            case EOS_EExternalAccountType::EOS_EAT_STEAM: return E_StoreKind::Steam;
            case EOS_EExternalAccountType::EOS_EAT_EPIC:  return E_StoreKind::Epic;
            default:                                      return E_StoreKind::None;
        }
    }

    struct FVerifyContext{
        TFunction<void(const FS_VerifiedPlatformToken&)> onDone;
    };

    struct FDisplayNameContext{
        TFunction<void(const FString&)> onDone;
        EOS_HConnect connect = nullptr;
        EOS_ProductUserId target = nullptr;
    };

    void EOS_CALL onVerifyIdToken(const EOS_Connect_VerifyIdTokenCallbackInfo* data){
        if(data == nullptr || !EOS_EResult_IsOperationComplete(data->ResultCode)){
            return;   // the SDK retries and calls again
        }
        FVerifyContext* context = static_cast<FVerifyContext*>(data->ClientData);
        FS_VerifiedPlatformToken verified;
        verified.ok = data->ResultCode == EOS_EResult::EOS_Success;
        if(verified.ok){
            verified.productUserId = LexToString(data->ProductUserId).ToLower();
            verified.accountInfoPresent = data->bIsAccountInfoPresent == EOS_TRUE;
            if(verified.accountInfoPresent){
                verified.store = storeFromAccountType(data->AccountIdType);
                verified.accountId = utf8OrEmpty(data->AccountId);
            }
            verified.clientId = utf8OrEmpty(data->ClientId);
            verified.deploymentId = utf8OrEmpty(data->DeploymentId);
        }else{
            UE_LOG(LogAwakenHandshake, Log, TEXT("EOS_Connect_VerifyIdToken failed: %s"), *LexToString(data->ResultCode));
        }
        TFunction<void(const FS_VerifiedPlatformToken&)> onDone = MoveTemp(context->onDone);
        delete context;
        runOnGameThread([onDone = MoveTemp(onDone), verified](){ onDone(verified); });
    }

    void EOS_CALL onQueryMappings(const EOS_Connect_QueryProductUserIdMappingsCallbackInfo* data){
        if(data == nullptr || !EOS_EResult_IsOperationComplete(data->ResultCode)){
            return;
        }
        FDisplayNameContext* context = static_cast<FDisplayNameContext*>(data->ClientData);
        FString displayName;
        if(data->ResultCode == EOS_EResult::EOS_Success){
            EOS_Connect_CopyProductUserInfoOptions options = {};
            options.ApiVersion = EOS_CONNECT_COPYPRODUCTUSERINFO_API_LATEST;
            options.TargetUserId = context->target;
            EOS_Connect_ExternalAccountInfo* info = nullptr;
            if(EOS_Connect_CopyProductUserInfo(context->connect, &options, &info) == EOS_EResult::EOS_Success && info != nullptr){
                displayName = utf8OrEmpty(info->DisplayName);
                EOS_Connect_ExternalAccountInfo_Release(info);
            }
        }
        TFunction<void(const FString&)> onDone = MoveTemp(context->onDone);
        delete context;
        runOnGameThread([onDone = MoveTemp(onDone), displayName](){ onDone(displayName); });
    }
}

bool AwakenEosAuth::isAvailable(){
    return getPlatform() != nullptr;
}

EOS_PlatformHandle* AwakenEosAuth::getPlatformHandle(){
    return getPlatform();
}

EOS_ProductUserIdDetails* AwakenEosAuth::getLocalUserHandle(){
    return getLocalUser(getConnect());
}

FString AwakenEosAuth::getLocalProductUserId(){
    const EOS_ProductUserId user = getLocalUser(getConnect());
    return user != nullptr ? LexToString(user).ToLower() : FString();
}

FString AwakenEosAuth::getLocalEpicAccountId(){
    const EOS_HPlatform platform = getPlatform();
    const EOS_HAuth auth = platform != nullptr ? EOS_Platform_GetAuthInterface(platform) : nullptr;
    if(auth == nullptr || EOS_Auth_GetLoggedInAccountsCount(auth) < 1){
        return FString();
    }
    const EOS_EpicAccountId account = EOS_Auth_GetLoggedInAccountByIndex(auth, 0);
    return account != nullptr ? LexToString(account) : FString();
}

FString AwakenEosAuth::copyLocalIdToken(){
    const EOS_HConnect connect = getConnect();
    const EOS_ProductUserId user = getLocalUser(connect);
    if(user == nullptr){
        return FString();
    }
    EOS_Connect_CopyIdTokenOptions options = {};
    options.ApiVersion = EOS_CONNECT_COPYIDTOKEN_API_LATEST;
    options.LocalUserId = user;
    EOS_Connect_IdToken* token = nullptr;
    const EOS_EResult result = EOS_Connect_CopyIdToken(connect, &options, &token);
    if(result != EOS_EResult::EOS_Success || token == nullptr){
        UE_LOG(LogAwakenHandshake, Warning, TEXT("EOS_Connect_CopyIdToken failed: %s"), *LexToString(result));
        return FString();
    }
    const FString jsonWebToken = utf8OrEmpty(token->JsonWebToken);
    EOS_Connect_IdToken_Release(token);
    return jsonWebToken;
}

void AwakenEosAuth::verifyIdToken(const FString& productUserId, const FString& jsonWebToken, TFunction<void(const FS_VerifiedPlatformToken& verified)> onDone){
    const EOS_HConnect connect = getConnect();
    const EOS_ProductUserId user = EOS_ProductUserId_FromString(TCHAR_TO_UTF8(*productUserId));
    if(connect == nullptr || user == nullptr || jsonWebToken.IsEmpty()){
        UE_LOG(LogAwakenHandshake, Warning, TEXT("The ID token of %s cannot be checked: %s."), *productUserId,
            connect == nullptr ? TEXT("no EOS platform is running") : TEXT("the id or the token is malformed"));
        runOnGameThread([onDone = MoveTemp(onDone)](){ onDone(FS_VerifiedPlatformToken()); });
        return;
    }
    const FTCHARToUTF8 tokenUtf8(*jsonWebToken);   // must live until the call returns; the SDK copies what it keeps
    EOS_Connect_IdToken idToken = {};
    idToken.ApiVersion = EOS_CONNECT_IDTOKEN_API_LATEST;
    idToken.ProductUserId = user;
    idToken.JsonWebToken = tokenUtf8.Get();
    EOS_Connect_VerifyIdTokenOptions options = {};
    options.ApiVersion = EOS_CONNECT_VERIFYIDTOKEN_API_LATEST;
    options.IdToken = &idToken;
    EOS_Connect_VerifyIdToken(connect, &options, new FVerifyContext{MoveTemp(onDone)}, &onVerifyIdToken);
}

FString AwakenEosAuth::getLocalDeploymentId(){
    IEOSSDKManager* manager = IEOSSDKManager::Get();
    if(manager == nullptr){
        return FString();
    }
    for(const IEOSPlatformHandlePtr& platform : manager->GetActivePlatforms()){
        if(!platform.IsValid() || platform->GetConfigName().IsEmpty()){
            continue;   // a platform made from raw options has no named config to read
        }
        if(const FEOSSDKPlatformConfig* config = manager->GetPlatformConfig(platform->GetConfigName())){
            return config->DeploymentId;
        }
    }
    return FString();
}

void AwakenEosAuth::queryDisplayName(const FString& productUserId, TFunction<void(const FString& displayName)> onDone){
    const EOS_HConnect connect = getConnect();
    const EOS_ProductUserId localUser = getLocalUser(connect);
    const EOS_ProductUserId target = EOS_ProductUserId_FromString(TCHAR_TO_UTF8(*productUserId));
    if(connect == nullptr || localUser == nullptr || target == nullptr){
        runOnGameThread([onDone = MoveTemp(onDone)](){ onDone(FString()); });
        return;
    }
    FDisplayNameContext* context = new FDisplayNameContext{MoveTemp(onDone), connect, target};
    EOS_ProductUserId targets[1] = {target};
    EOS_Connect_QueryProductUserIdMappingsOptions options = {};
    options.ApiVersion = EOS_CONNECT_QUERYPRODUCTUSERIDMAPPINGS_API_LATEST;
    options.LocalUserId = localUser;
    options.ProductUserIds = targets;
    options.ProductUserIdCount = 1;
    EOS_Connect_QueryProductUserIdMappings(connect, &options, context, &onQueryMappings);
}

#else   // no EOS SDK in this build: everything answers "signed out" and fails closed

bool AwakenEosAuth::isAvailable(){ return false; }
FString AwakenEosAuth::getLocalProductUserId(){ return FString(); }
FString AwakenEosAuth::getLocalEpicAccountId(){ return FString(); }
FString AwakenEosAuth::copyLocalIdToken(){ return FString(); }
FString AwakenEosAuth::getLocalDeploymentId(){ return FString(); }

void AwakenEosAuth::verifyIdToken(const FString& productUserId, const FString& jsonWebToken, TFunction<void(const FS_VerifiedPlatformToken& verified)> onDone){
    UE_LOG(LogAwakenHandshake, Error, TEXT("This build has no EOS SDK (EOSShared plugin off), so no ID token can be checked."));
    runOnGameThread([onDone = MoveTemp(onDone)](){ onDone(FS_VerifiedPlatformToken()); });
}

void AwakenEosAuth::queryDisplayName(const FString& productUserId, TFunction<void(const FString& displayName)> onDone){
    runOnGameThread([onDone = MoveTemp(onDone)](){ onDone(FString()); });
}

#endif
