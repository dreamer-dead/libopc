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

#ifndef OPC_REMOTE_HOST_HPP
#define OPC_REMOTE_HOST_HPP

#include <string>

#include <opc/opc_host.hpp>
#include <comcat.h>
#include <opc/idl/OpcEnum.h>

namespace opc
{
	class remote_host final : public host_base<IOPCServerList>
	{
	public:
		remote_host() = delete;
		explicit remote_host(LPCOLESTR host_name);
		~remote_host() final = default;

		remote_host(const remote_host&) = delete;
		remote_host& operator=(const remote_host&) = delete;
		remote_host(remote_host&&) = delete;
		remote_host& operator=(remote_host&&) = delete;

		const std::basic_string<OLECHAR>& host_name() const { return host_name_; }

	protected:
		void get_clsid(const CATID& cat_id, LPCOLESTR server_name, CLSID& server_id) final;
		std::unique_ptr<da_server> connect_to(const CLSID& clsid) final;

	private:
		const std::basic_string<OLECHAR> host_name_;
	};
} // namespace opc

#endif // OPC_REMOTE_HOST_HPP
