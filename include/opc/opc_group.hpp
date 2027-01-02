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

#ifndef OPC_GROUP_HPP
#define OPC_GROUP_HPP

#include <list>
#include <memory>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <atlbase.h>

#include <opc/idl/opcda.h>

namespace opc
{
	class item;

	struct item_data_changed;

	class group
	{
	public:
		group() = delete;
		group(LPCWSTR name, bool active, DWORD updateMs, FLOAT deadBand, IOPCServer* serverPtr);
		~group();

		group(const group&) = delete;
		group& operator=(const group&) = delete;
		group(group&&) = delete;
		group& operator=(group&&) = delete;

		void remove(bool force);

		std::shared_ptr<item> add_item(LPCWSTR name, bool active);
		void clear();

		void enable_callback(item_data_changed* ptr);
		void enable_callback_unk(void* unk_ptr);
		void disable_callback();

		void item_changed(DWORD transaction, OPCHANDLE client, const VARIANT& v, const FILETIME& ft, const WORD qual);

		ATL::CComPtr<IOPCItemMgt>& item_mgt() { return item_mgt_; }
		ATL::CComPtr<IOPCGroupStateMgt>& group_mgt() { return state_mgt_; }

	protected:
		friend class item;

		IOPCSyncIO* sync_io() const { return sync_io_; }

		std::wstring name_;
		ATL::CComPtr<IOPCServer> server_ptr_;
		std::list<std::shared_ptr<item>> items_;
		item_data_changed* data_changed_ptr_ = nullptr;

		// OPC
		OPCHANDLE handle_ = 0;
		ATL::CComPtr<IOPCGroupStateMgt> state_mgt_;
		ATL::CComPtr<IOPCSyncIO> sync_io_;
		ATL::CComPtr<IOPCItemMgt> item_mgt_;
		ATL::CComPtr<IOPCDataCallback> data_callback_;
		DWORD advise_hint_ = 0;
	};
} // namespace opc

#endif // OPC_GROUP_HPP
