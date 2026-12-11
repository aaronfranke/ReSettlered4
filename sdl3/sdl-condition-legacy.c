/* SDL_syscond_cv.c works on SDL's Windows mutexes; with the generic ones (SDLOldWindows.cmake)
 * the generic condition variables take its place */
#include "SDL_internal.h"
#include "thread/generic/SDL_syscond_c.h"
SDL_Condition *SDL_CreateCondition(void)
{
    return SDL_CreateCondition_generic();
}
void SDL_DestroyCondition(SDL_Condition *condition)
{
    SDL_DestroyCondition_generic(condition);
}
void SDL_SignalCondition(SDL_Condition *condition)
{
    SDL_SignalCondition_generic(condition);
}
void SDL_BroadcastCondition(SDL_Condition *condition)
{
    SDL_BroadcastCondition_generic(condition);
}
bool SDL_WaitConditionTimeoutNS(SDL_Condition *condition, SDL_Mutex *mutex, Sint64 timeout)
{
    return SDL_WaitConditionTimeoutNS_generic(condition, mutex, timeout);
}
