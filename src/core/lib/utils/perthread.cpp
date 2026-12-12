//==================================================================================
// BSD 2-Clause License
//
// Copyright (c) 2014-2022, NJIT, Duality Technologies Inc. and other contributors
//
// All rights reserved.
//
// Author TPOC: contact@openfhe.org
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice, this
//    list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
// AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
// IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
// DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
// FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
// DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
// SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
// CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
// OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
//==================================================================================

/*
  Deletes the objects of PerThread() when their thread ends, where they are kept on the heap
 */

#include "utils/perthread.h"

#if defined(OPENFHE_PERTHREAD_ON_HEAP)

    #include <pthread.h>

    #include <memory>

    #include "utils/exception.h"

namespace lbcrypto {
namespace perthread_internal {

namespace {

// one entry of a thread's list of objects to delete
struct Entry {
    void* obj;
    void (*del)(void*);
    Entry* next;
};

pthread_key_t key;
pthread_once_t keyOnce = PTHREAD_ONCE_INIT;
bool keyMade = false;

// The thread library calls this when a thread ends, with the head of that thread's list. The list arrives as
// the argument, so nothing here reads the thread's thread_local storage, which may be gone by then. The
// objects are deleted in the reverse of the order in which they were created.
void DeleteAll(void* head) {
    auto* entry = static_cast<Entry*>(head);
    while (entry != nullptr) {
        Entry* next = entry->next;
        entry->del(entry->obj);
        delete entry;
        entry = next;
    }
}

void MakeKey() {
    keyMade = (pthread_key_create(&key, DeleteAll) == 0);
}

}  // namespace

void DeleteAtThreadExit(void* obj, void (*del)(void*)) {
    pthread_once(&keyOnce, MakeKey);
    if (!keyMade)
        OPENFHE_THROW("pthread_key_create() failed");

    auto entry = std::make_unique<Entry>();
    entry->obj = obj;
    entry->del = del;
    entry->next = static_cast<Entry*>(pthread_getspecific(key));
    if (pthread_setspecific(key, entry.get()) != 0)
        OPENFHE_THROW("pthread_setspecific() failed");
    entry.release();
}

}  // namespace perthread_internal
}  // namespace lbcrypto

#endif  // OPENFHE_PERTHREAD_ON_HEAP
