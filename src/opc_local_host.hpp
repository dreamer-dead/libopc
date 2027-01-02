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

#ifndef OPC_LOCALHOST_HPP
#define OPC_LOCALHOST_HPP

#include <opc/opc_host.hpp>
#include <comcat.h>

namespace opc
{
	class local_host final : public host_base<ICatInformation>
	{
	public:
		local_host();
		~local_host() final = default;

		local_host(const local_host&) = delete;
		local_host& operator=(const local_host&) = delete;
		local_host(local_host&&) = delete;
		local_host& operator=(local_host&&) = delete;

	protected:
		// host_base<ICatInformation> overrides:
		std::unique_ptr<da_server> connect_to(const CLSID& clsid) final;
		void get_clsid(const CATID& cat_id, LPCOLESTR server_name, CLSID& server_id) final;
	};
} // namespace opc

#endif // OPC_LOCALHOST_HPP
