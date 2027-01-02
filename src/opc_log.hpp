/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#if defined _MSC_VER && (_MSC_VER >= 1000)
#pragma once
#endif

#ifndef OPC_LOG_HPP
#define OPC_LOG_HPP

#ifndef LIBOPC_DEBUG_LOG
#define LIBOPC_DEBUG_LOG 0
#endif

#if LIBOPC_DEBUG_LOG
#include <cstdio>
#define DPRINT(...) std::printf(__VA_ARGS__)
#define DWPRINT(...) std::wprintf(__VA_ARGS__)
#else
#define DPRINT(...) ((void)0)
#define DWPRINT(...) ((void)0)
#endif

#endif // OPC_LOG_HPP
