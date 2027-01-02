/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#include <opc/opc_exception.hpp>
#include <opc/opc_item.hpp>
#include "opc_log.hpp"
#include "opc_memory.hpp"

namespace
{
	std::vector<WCHAR> make_item_name_buffer(LPCWSTR name)
	{
		if (name == nullptr || *name == L'\0')
		{
			throw opc::opc_exception(E_INVALIDARG, OLESTR("Invalid item name"));
		}

		std::vector<WCHAR> buffer(lstrlenW(name) + 1);
		lstrcpynW(buffer.data(), name, static_cast<int>(buffer.size()));
		return buffer;
	}
} // namespace

namespace opc
{
	item::item(LPCWSTR name, bool active, group& g) : sync_io_(g.sync_io()), name_(make_item_name_buffer(name))
	{
		if (!g.item_mgt() || !sync_io_)
		{
			throw opc_exception(CO_E_OBJNOTCONNECTED, OLESTR("Parent group is no longer valid"));
		}

		client_ = OPCHANDLE(intptr_t(this));

		OPCITEMDEF item_def;
		item_def.szItemID = name_.data();
		item_def.szAccessPath = nullptr;
		item_def.bActive = active ? TRUE : FALSE;
		item_def.hClient = client_;
		item_def.dwBlobSize = 0;
		item_def.pBlob = nullptr;
		item_def.vtRequestedDataType = VT_EMPTY;

		cotask_holder<HRESULT> item_result;
		cotask_holder<OPCITEMRESULT> item_details;
		HRESULT result = g.item_mgt()->AddItems(1, &item_def, item_details.addr(), item_result.addr());
		if (FAILED(result))
		{
			DWPRINT(L"item::item( %ls ) failed! HR = 0x%lx\n", name, static_cast<unsigned long>(result));

			throw opc_exception(result, OLESTR("Failed to add item"));
		}

		DWPRINT(L"item::item( %ls ) created! hClient = 0x%lX\n", name, static_cast<unsigned long>(item_def.hClient));

		cotask_holder<BYTE> blob_holder(item_details[0].pBlob);
		if (FAILED(item_result[0]))
		{
			throw opc_exception(item_result[0], OLESTR("Failed to add item"));
		}

		handle_ = item_details[0].hServer;
		data_type_ = item_details[0].vtCanonicalDataType;
		access_rights_ = item_details[0].dwAccessRights;
	}

	item::data::data(const FILETIME& time, WORD qual, const VARIANT& val, HRESULT err)
	    : timestamp(time), quality(qual), error(err)
	{
		VariantInit(&value);
		HRESULT result = VariantCopy(&value, &val);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("VarCopy failed"));
		}
	}

	item::data::data(const data& other) : timestamp(other.timestamp), quality(other.quality), error(other.error)
	{
		VariantInit(&value);
		HRESULT result = VariantCopy(&value, &other.value);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("VarCopy failed"));
		}
	}

	item::data& item::data::operator=(const data& other)
	{
		if (this != &other)
		{
			HRESULT result = VariantCopy(&value, &other.value);
			if (FAILED(result))
			{
				throw opc_exception(result, OLESTR("VarCopy failed"));
			}

			timestamp = other.timestamp;
			quality = other.quality;
			error = other.error;
		}
		return *this;
	}

	item::data::data(data&& other) noexcept
	    : timestamp(other.timestamp), quality(other.quality), value(other.value), error(other.error)
	{
		VariantInit(&other.value);
	}

	item::data& item::data::operator=(data&& other) noexcept
	{
		if (this != &other)
		{
			VariantClear(&value);
			timestamp = other.timestamp;
			quality = other.quality;
			value = other.value;
			error = other.error;
			VariantInit(&other.value);
		}
		return *this;
	}

	void item::data::set(const OPCITEMSTATE& itemState)
	{
		HRESULT result = VariantCopy(&value, &itemState.vDataValue);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("VarCopy failed"));
		}

		timestamp = itemState.ftTimeStamp;
		quality = itemState.wQuality;
	}

	void item::data::set(const FILETIME& time, WORD qual, const VARIANT& val)
	{
		HRESULT result = VariantCopy(&value, &val);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("VarCopy failed"));
		}

		timestamp = time;
		quality = qual;
	}

	void item::read(data& v, OPCDATASOURCE source)
	{
		if (!sync_io_)
		{
			throw opc_exception(CO_E_OBJNOTCONNECTED, OLESTR("Parent group is no longer valid"));
		}

		cotask_holder<HRESULT> item_result;
		cotask_holder<OPCITEMSTATE> item_state;

		HRESULT result = sync_io_->Read(source, 1, &handle_, item_state.addr(), item_result.addr());
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("Read failed"));
		}

		if (FAILED(item_result[0]))
		{
			throw opc_exception(item_result[0], OLESTR("Read failed"));
		}

		v.set(item_state[0]);

		VariantClear(&item_state[0].vDataValue);
	}
} // namespace opc
