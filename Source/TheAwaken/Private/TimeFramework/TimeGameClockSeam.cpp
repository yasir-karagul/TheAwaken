#include "TimeFramework/TimeGameClockSeam.h"
#include "TimeFramework/TimeSubsystem.h"

int64 UTimeGameClockSeam::getGameTime_Implementation(){
    const UTimeSubsystem* subsystem = time.Get();
    return subsystem != nullptr ? subsystem->getGameTime() : 0;
}
