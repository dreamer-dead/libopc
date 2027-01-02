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

#ifndef OPC_HOST_HPP
#define OPC_HOST_HPP

#include <memory>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <atlbase.h>

#include <opc/idl/opcda.h>
#include <opc/opc_server.hpp>

namespace opc
{
	enum DA_VERSION
	{
		DA_10 = 10,
		DA_20 = 20,
		DA_30 = 30
	};

	struct host
	{
		host() = default;
		virtual ~host() = default;

		host(const host&) = delete;
		host& operator=(const host&) = delete;
		host(host&&) = delete;
		host& operator=(host&&) = delete;

		virtual std::unique_ptr<da_server> connect(LPCOLESTR server_name, DA_VERSION version) = 0;
	};

	std::unique_ptr<host> make_local_host();
	std::unique_ptr<host> make_host(LPCOLESTR address);

	template <typename T>
	struct host_base : host
	{
		~host_base() override = default;

		std::unique_ptr<da_server> connect(LPCOLESTR server_name, DA_VERSION version) override
		{
			CLSID server_id{};

			switch (version)
			{
			case DA_20:
			{
				this->get_clsid(IID_CATID_OPCDAServer20, server_name, server_id);
			}
			break;

			case DA_30:
			{
				this->get_clsid(IID_CATID_OPCDAServer30, server_name, server_id);
			}
			break;

			default:
				return nullptr;
			}

			return connect_to(server_id);
		}

	protected:
		host_base() = default;

		host_base(const host_base&) = delete;
		host_base& operator=(const host_base&) = delete;
		host_base(host_base&&) = delete;
		host_base& operator=(host_base&&) = delete;

		virtual std::unique_ptr<da_server> connect_to(const CLSID& clsid) = 0;

		virtual void get_clsid(const CATID& cat_id, LPCOLESTR server_name, CLSID& clsid) = 0;

		ATL::CComPtr<T> root_;
	};
} // namespace opc

#endif // OPC_HOST_HPP
