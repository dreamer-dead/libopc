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

#ifndef OPC_MEMORY_HPP
#define OPC_MEMORY_HPP

#include <ObjBase.h>

namespace opc
{
	struct memory_manager
	{
		memory_manager(IMalloc* manager) : memory_manager_(manager) {}

		void free(void* p) { memory_manager_->Free(p); }

		virtual ~memory_manager() = default;

	private:
		IMalloc* memory_manager_;
	};

	template <typename T>
	struct memory_holder
	{
		T* value;
		memory_manager& manager;

		memory_holder(memory_manager& m, T* const v) : value(v), manager(m) {}

		explicit memory_holder(memory_manager& m) : value(nullptr), manager(m) {}

		T* get() const { return value; }

		T** addr() { return &value; }

		T& operator[](unsigned int idx) { return value[idx]; }

		const T& operator[](unsigned int idx) const { return value[idx]; }

		~memory_holder()
		{
			if (nullptr != value)
				manager.free(value);
		}
	};

	template <typename T>
	struct cotask_holder
	{
		T* value;

		cotask_holder(T* const v) : value(v) {}

		cotask_holder() : value(nullptr) {}

		T* get() const { return value; }

		T** addr() { return &value; }

		T& operator[](unsigned int idx) { return value[idx]; }

		const T& operator[](unsigned int idx) const { return value[idx]; }

		T* operator->() { return value; }

		~cotask_holder()
		{
			if (nullptr != value)
			{
				::CoTaskMemFree(value);
				value = nullptr;
			}
		}
	};
} // namespace opc

#endif // OPC_MEMORY_HPP
