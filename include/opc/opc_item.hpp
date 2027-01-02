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

#ifndef OPC_ITEM_HPP
#define OPC_ITEM_HPP

#include <vector>

#include <opc/opc_group.hpp>

namespace opc
{
	class item
	{
	public:
		struct data
		{
			FILETIME timestamp{};
			WORD quality = 0;
			VARIANT value{};
			HRESULT error = S_OK;

			data() noexcept { VariantInit(&value); }
			explicit data(HRESULT err) noexcept : error(err) { VariantInit(&value); }
			data(const FILETIME& time, WORD qual, const VARIANT& val, HRESULT err);

			data(const data& other);
			data& operator=(const data& other);
			data(data&& other) noexcept;
			data& operator=(data&& other) noexcept;
			~data() noexcept { VariantClear(&value); }

			void set(const OPCITEMSTATE& itemState);
			void set(const FILETIME& time, WORD qual, const VARIANT& val);
		};

		item() = delete;
		item(LPCWSTR name, bool active, group& g);
		~item() = default;

		item(const item&) = delete;
		item& operator=(const item&) = delete;
		item(item&&) = delete;
		item& operator=(item&&) = delete;

		void read(data& v, OPCDATASOURCE source);

		OPCHANDLE client() const { return client_; }

		LPCWSTR name() const { return name_.data(); }

	protected:
		ATL::CComPtr<IOPCSyncIO> sync_io_;

		// OPC
		OPCHANDLE handle_ = 0;
		OPCHANDLE client_ = 0;
		VARTYPE data_type_ = VT_EMPTY;
		DWORD access_rights_ = 0;
		std::vector<WCHAR> name_;
	};

	struct item_data_changed
	{
		item_data_changed() = default;
		virtual ~item_data_changed() = default;

		item_data_changed(const item_data_changed&) = delete;
		item_data_changed& operator=(const item_data_changed&) = delete;
		item_data_changed(item_data_changed&&) = delete;
		item_data_changed& operator=(item_data_changed&&) = delete;

		virtual void data_changed(item* it, const item::data& update) = 0;
	};

} // namespace opc

#endif // OPC_ITEM_HPP
