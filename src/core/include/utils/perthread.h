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
  One object per thread, in place of a thread_local object that has a destructor
 */

#ifndef SRC_CORE_INCLUDE_UTILS_PERTHREAD_H_
#define SRC_CORE_INCLUDE_UTILS_PERTHREAD_H_

#include <memory>

// GCC for MinGW-w64 emulates thread-local storage, unless it was configured for native storage. With the
// emulation, a thread that ends has its thread_local objects freed before their destructors run (GCC bug
// 80816), so a destructor reads freed memory. OpenMP worker threads do end: libgomp ends them when a parallel
// region asks for fewer threads than the one before it. With such a compiler PerThread() keeps the object on
// the heap, reaches it through a thread_local pointer (which has no destructor), and has the thread library
// delete it when the thread ends. OPENFHE_PERTHREAD_ON_HEAP can also be defined by hand where pthreads exist.
#if !defined(OPENFHE_PERTHREAD_ON_HEAP) && defined(__MINGW32__) && defined(__GNUC__)
    #ifndef __clang__
        #if __has_include(<pthread.h>)
            #define OPENFHE_PERTHREAD_ON_HEAP
        #endif
    #endif
#endif

namespace lbcrypto {

#if defined(OPENFHE_PERTHREAD_ON_HEAP)
namespace perthread_internal {

/**
 * @brief Arranges for del(obj) to be called when the calling thread ends.
 * @param obj the object to delete
 * @param del the function that deletes it
 */
void DeleteAtThreadExit(void* obj, void (*del)(void*));

}  // namespace perthread_internal
#endif

/**
 * @brief Returns the calling thread's object of type T. The object is value-initialized when the thread first
 * asks for it and destroyed when the thread ends. There is one object per thread for each T, so T should be a
 * type that is local to the calling function; the function then has an object of its own.
 * @return a reference to the calling thread's object
 */
template <typename T>
T& PerThread() {
#if defined(OPENFHE_PERTHREAD_ON_HEAP)
    thread_local T* obj = nullptr;
    if (obj == nullptr) {
        auto owner = std::make_unique<T>();
        perthread_internal::DeleteAtThreadExit(owner.get(), [](void* p) { delete static_cast<T*>(p); });
        obj = owner.release();
    }
    return *obj;
#else
    thread_local T obj{};
    return obj;
#endif
}

}  // namespace lbcrypto

#endif  // SRC_CORE_INCLUDE_UTILS_PERTHREAD_H_
