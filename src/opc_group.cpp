/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#include <memory>
#include <utility>

#include "opc_data_callback.hpp"
#include <opc/opc_exception.hpp>
#include <opc/opc_group.hpp>
#include <opc/opc_item.hpp>
#include "opc_log.hpp"

namespace
{
	std::wstring validate_group_name(LPCWSTR name)
	{
		if (name == nullptr)
		{
			throw opc::opc_exception(E_INVALIDARG, OLESTR("Invalid group name"));
		}
		return name;
	}
} // namespace

namespace opc
{
	group::group(LPCWSTR name, bool active, DWORD updateMs, FLOAT deadBand, IOPCServer* serverPtr)
	    : name_(validate_group_name(name)), server_ptr_(serverPtr)
	{
		if (!server_ptr_)
		{
			throw opc_exception(E_INVALIDARG, OLESTR("Invalid IOPCServer pointer"));
		}

		DWORD rev_update_ms = 0;
		HRESULT result =
		    server_ptr_->AddGroup(name_.c_str(), (active ? TRUE : FALSE), updateMs, 0, nullptr, &deadBand, 0, &handle_,
			                      &rev_update_ms, IID_IOPCGroupStateMgt, (LPUNKNOWN*)&state_mgt_);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("Failed to Add group"));
		}

		result = state_mgt_->QueryInterface(IID_IOPCSyncIO, (void**)&sync_io_);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("Failed to get IID_IOPCSyncIO"));
		}

		result = state_mgt_->QueryInterface(IID_IOPCItemMgt, (void**)&item_mgt_);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("Failed to get IID_IOPCItemMgt"));
		}
	}

	group::~group()
	{
		// Unadvise callbacks before destroying items so no RPC OnDataChange can
		// arrive for a destroyed item.
		try
		{
			this->disable_callback();
		}
		catch (...) // NOLINT(bugprone-empty-catch)
		{
		}

		this->clear();

		// Prevent any exceptions from our destructor.
		try
		{
			this->remove(true);
		}
		catch (...) // NOLINT(bugprone-empty-catch)
		{
		}
	}

	void group::enable_callback_unk(void* unk_ptr)
	{
		DWPRINT(L"group(%ls) enable_callback()\n", name_.c_str());

		auto* ptr = static_cast<IUnknown*>(unk_ptr);
		if (ptr == nullptr)
		{
			throw opc::opc_exception(E_INVALIDARG, OLESTR("Invalid ptr!"));
		}

		if (!item_mgt_)
		{
			throw opc::opc_exception(CO_E_OBJNOTCONNECTED, OLESTR("Group has been removed"));
		}

		ATL::CComPtr<IOPCDataCallback> callback_ptr;
		HRESULT res = ptr->QueryInterface(IID_IOPCDataCallback, (VOID**)&callback_ptr);
		if (FAILED(res))
		{
			throw opc::opc_exception(res, OLESTR("ptr->QueryInterface( IID_IOPCDataCallback ) failed!"));
		}

		DWORD cookie = 0;
		res = ATL::AtlAdvise(item_mgt_, callback_ptr, IID_IOPCDataCallback, &cookie);
		if (FAILED(res))
		{
			throw opc_exception(res, OLESTR("AtlAdvise failed!"));
		}

		advise_hint_ = cookie;
		data_callback_ = std::move(callback_ptr);
	}

	void group::enable_callback(item_data_changed* ptr)
	{
		DWPRINT(L"group(%ls) enable_callback()\n", name_.c_str());

		if (ptr == nullptr)
		{
			throw opc_exception(E_INVALIDARG, OLESTR("Invalid callback pointer"));
		}

		if (!item_mgt_)
		{
			throw opc_exception(CO_E_OBJNOTCONNECTED, OLESTR("Group has been removed"));
		}

		if (!data_callback_)
		{
			ATL::CComPtr<IOPCDataCallback> dc(new data_callback(*this));
			DWORD cookie = 0;
			HRESULT res = ATL::AtlAdvise(item_mgt_, dc, IID_IOPCDataCallback, &cookie);
			if (FAILED(res))
			{
				throw opc_exception(res, OLESTR("AtlAdvise failed!"));
			}

			advise_hint_ = cookie;
			data_changed_ptr_ = ptr;
			data_callback_ = std::move(dc);
		}
	}

	void group::item_changed(DWORD transaction, OPCHANDLE client, const VARIANT& v, const FILETIME& ft, const WORD qual)
	{
		if (data_changed_ptr_)
		{
			if (item* it = reinterpret_cast<item*>(client)) // NOLINT(performance-no-int-to-ptr)
			{
				data_changed_ptr_->data_changed(it, item::data(ft, qual, v, S_OK));
			}
		}
	}

	void group::disable_callback()
	{
		DWPRINT(L"group(%ls) disable_callback()\n", name_.c_str());

		if (data_callback_)
		{
			ATL::CComPtr<IOPCDataCallback> callback = std::move(data_callback_);
			const DWORD cookie = advise_hint_;
			advise_hint_ = 0;
			data_changed_ptr_ = nullptr;

			if (cookie != 0 && item_mgt_)
			{
				HRESULT res = ATL::AtlUnadvise(item_mgt_, IID_IOPCDataCallback, cookie);
				if (FAILED(res))
				{
					throw opc_exception(res, OLESTR("AtlUnadvise failed!"));
				}
			}
		}
	}

	void group::remove(bool force)
	{
		if (handle_ != 0)
		{
			this->disable_callback();
			sync_io_.Release();
			item_mgt_.Release();
			state_mgt_.Release();
			server_ptr_->RemoveGroup(handle_, force ? TRUE : FALSE);
			handle_ = 0;
		}
	}

	std::shared_ptr<item> group::add_item(LPCWSTR name, bool active)
	{
		DWPRINT(L"group::add_item( %ls, %ls )\n", (name ? name : L"(null)"), (active ? L"active" : L"inactive"));

		auto it = std::make_shared<item>(name, active, *this);
		items_.push_back(it);
		return it;
	}

	void group::clear()
	{
		items_.clear();
	}
} // namespace opc
