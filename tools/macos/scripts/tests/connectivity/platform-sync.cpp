#include "Platform.h"
#include <QMutex>
#include <QSemaphore>

namespace melonDS::Platform
{
Mutex* Mutex_Create() { return (Mutex*)new QMutex(); }
void Mutex_Free(Mutex* mutex) { delete (QMutex*)mutex; }
void Mutex_Lock(Mutex* mutex) { ((QMutex*)mutex)->lock(); }
void Mutex_Unlock(Mutex* mutex) { ((QMutex*)mutex)->unlock(); }
Semaphore* Semaphore_Create() { return (Semaphore*)new QSemaphore(); }
void Semaphore_Free(Semaphore* sema) { delete (QSemaphore*)sema; }
void Semaphore_Reset(Semaphore* sema)
{
    auto* semaphore=(QSemaphore*)sema;
    semaphore->acquire(semaphore->available());
}
bool Semaphore_TryWait(Semaphore* sema, int timeout_ms)
{
    if (!timeout_ms) return ((QSemaphore*)sema)->tryAcquire(1);
    return ((QSemaphore*)sema)->tryAcquire(1,timeout_ms);
}
void Semaphore_Post(Semaphore* sema, int count) { ((QSemaphore*)sema)->release(count); }
}
