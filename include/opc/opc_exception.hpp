/*
 *
 */

#if defined _MSC_VER && (_MSC_VER >= 1000)
#pragma once
#endif

#ifndef OPC_EXCEPTION_HPP
#define OPC_EXCEPTION_HPP

#include <stdexcept>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wtypes.h>

namespace opc
{
	struct opc_exception : public std::exception
	{
		explicit opc_exception(HRESULT res);
		explicit opc_exception(LPCOLESTR message);
		opc_exception(HRESULT res, LPCOLESTR message);
		opc_exception(const opc_exception&) = default;

		virtual LPCOLESTR ole_what() const;
		HRESULT error_code() const { return this->result_; }

	private:
		opc_exception& operator=(const opc_exception&) = delete;

		std::basic_string<OLECHAR> message_;
		const HRESULT result_;
	};
} // namespace opc

#endif // OPC_EXCEPTION_HPP
