/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <type_traits>
#include <utility>

#include <opc/opc_exception.hpp>
#include <opc/opc_item.hpp>
#include <opc/utils/encode.hpp>
#include "opc_memory.hpp"

namespace
{
	class MockMalloc final : public IMalloc
	{
	public:
		ULONG free_count = 0;
		void* last_freed = nullptr;

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override
		{
			if (!ppv)
			{
				return E_POINTER;
			}
			if (riid == IID_IUnknown || riid == IID_IMalloc)
			{
				*ppv = static_cast<IMalloc*>(this);
				AddRef();
				return S_OK;
			}
			*ppv = nullptr;
			return E_NOINTERFACE;
		}

		ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
		ULONG STDMETHODCALLTYPE Release() override { return 1; }

		void* STDMETHODCALLTYPE Alloc(SIZE_T cb) override { return ::operator new(cb); }
		void* STDMETHODCALLTYPE Realloc(void* /*pv*/, SIZE_T /*cb*/) override { return nullptr; }

		void STDMETHODCALLTYPE Free(void* pv) override
		{
			++free_count;
			last_freed = pv;
			::operator delete(pv);
		}

		SIZE_T STDMETHODCALLTYPE GetSize(void* /*pv*/) override { return static_cast<SIZE_T>(-1); }
		int STDMETHODCALLTYPE DidAlloc(void* /*pv*/) override { return -1; }
		void STDMETHODCALLTYPE HeapMinimize() override {}
	};
} // namespace

TEST(EncodeTest, IdentityConversions)
{
	EXPECT_EQ((utils::encode<char, char>("hello")), "hello");
	EXPECT_EQ((utils::encode<wchar_t, wchar_t>(L"world")), L"world");
}

TEST(EncodeTest, NarrowAndWidenRoundTrip)
{
	const std::string narrow = "OPC.Server.1";
	const std::wstring wide = utils::encode<wchar_t>(narrow);
	EXPECT_EQ(wide, L"OPC.Server.1");
	EXPECT_EQ(utils::encode<char>(wide), narrow);
}

TEST(EncodeTest, EmptyStrings)
{
	EXPECT_EQ(utils::encode<wchar_t>(std::string()), L"");
	EXPECT_EQ(utils::encode<char>(std::wstring()), "");
}

TEST(ExceptionTest, ConstructedFromHResultOnly)
{
	const opc::opc_exception ex(E_ACCESSDENIED);
	EXPECT_EQ(ex.error_code(), E_ACCESSDENIED);
	EXPECT_STREQ(ex.what(), "opc_exception");

	const std::wstring msg(ex.ole_what());
	EXPECT_NE(msg.find(L"HRESULT = 0x80070005"), std::wstring::npos);
}

TEST(ExceptionTest, ConstructedFromMessageOnly)
{
	const opc::opc_exception ex(OLESTR("custom failure"));
	EXPECT_EQ(ex.error_code(), E_FAIL);
	EXPECT_STREQ(ex.ole_what(), L"custom failure");
}

TEST(ExceptionTest, ConstructedFromHResultAndMessage)
{
	const opc::opc_exception ex(E_INVALIDARG, OLESTR("bad argument"));
	EXPECT_EQ(ex.error_code(), E_INVALIDARG);

	const std::wstring msg(ex.ole_what());
	EXPECT_NE(msg.find(L"0x80070057"), std::wstring::npos);
	EXPECT_NE(msg.find(L"bad argument"), std::wstring::npos);
}

TEST(ExceptionTest, CopyConstructionPreservesState)
{
	const opc::opc_exception original(E_OUTOFMEMORY, OLESTR("oom"));
	const opc::opc_exception copy(original);
	EXPECT_EQ(copy.error_code(), original.error_code());
	EXPECT_STREQ(copy.ole_what(), original.ole_what());
}

TEST(ExceptionTest, TypeTraitsAndNoexceptGuarantees)
{
	static_assert(!std::is_default_constructible_v<opc::opc_exception>);
	static_assert(std::is_nothrow_constructible_v<opc::opc_exception, HRESULT>);
	static_assert(std::is_nothrow_constructible_v<opc::opc_exception, LPCOLESTR>);
	static_assert(std::is_nothrow_constructible_v<opc::opc_exception, HRESULT, LPCOLESTR>);
	static_assert(std::is_nothrow_copy_constructible_v<opc::opc_exception>);
	static_assert(std::is_nothrow_copy_assignable_v<opc::opc_exception>);
	static_assert(std::is_nothrow_move_constructible_v<opc::opc_exception>);
	static_assert(std::is_nothrow_move_assignable_v<opc::opc_exception>);

	opc::opc_exception a(E_ACCESSDENIED, OLESTR("denied"));
	opc::opc_exception b(E_FAIL, OLESTR("other"));
	b = a;
	EXPECT_EQ(b.error_code(), E_ACCESSDENIED);
	EXPECT_STREQ(b.ole_what(), a.ole_what());

	opc::opc_exception c(std::move(b));
	EXPECT_EQ(c.error_code(), E_ACCESSDENIED);
	EXPECT_STREQ(c.ole_what(), a.ole_what());
}

TEST(ExceptionTest, HandlesNullAndLongMessagesSafely)
{
	const opc::opc_exception null_msg(static_cast<LPCOLESTR>(nullptr));
	EXPECT_EQ(null_msg.error_code(), E_FAIL);
	EXPECT_STREQ(null_msg.ole_what(), L"");

	const opc::opc_exception hr_null_msg(E_INVALIDARG, nullptr);
	EXPECT_EQ(hr_null_msg.error_code(), E_INVALIDARG);
	EXPECT_STREQ(hr_null_msg.ole_what(), L"HRESULT = 0x80070057");

	const std::wstring huge(512, L'x');
	const opc::opc_exception truncated(E_FAIL, huge.c_str());
	const std::wstring actual(truncated.ole_what());
	EXPECT_EQ(actual.size(), opc::opc_exception::max_message_length - 1);
	EXPECT_EQ(actual.find(L"HRESULT = 0x80004005\n"), 0u);
}

TEST(MemoryTest, CotaskHolderManagesAllocation)
{
	DWORD* raw = static_cast<DWORD*>(::CoTaskMemAlloc(sizeof(DWORD) * 3));
	ASSERT_NE(raw, nullptr);
	raw[0] = 10;
	raw[1] = 20;
	raw[2] = 30;

	opc::cotask_holder<DWORD> holder(raw);
	EXPECT_EQ(holder.get(), raw);
	EXPECT_EQ(holder[0], 10u);
	EXPECT_EQ(holder[1], 20u);
	EXPECT_EQ(holder[2], 30u);
}

TEST(MemoryTest, CotaskHolderDefaultAndAddr)
{
	opc::cotask_holder<wchar_t> holder;
	EXPECT_EQ(holder.get(), nullptr);

	*holder.addr() = static_cast<wchar_t*>(::CoTaskMemAlloc(sizeof(wchar_t) * 4));
	ASSERT_NE(holder.get(), nullptr);
	std::memcpy(holder.get(), L"opc", sizeof(wchar_t) * 4);
	EXPECT_STREQ(holder.get(), L"opc");
}

TEST(MemoryTest, MemoryHolderFreesViaManager)
{
	MockMalloc mock_malloc;
	opc::memory_manager mgr(&mock_malloc);

	void* expected_ptr = nullptr;
	{
		int* raw = static_cast<int*>(mock_malloc.Alloc(sizeof(int) * 2));
		raw[0] = 42;
		raw[1] = 99;
		expected_ptr = raw;

		opc::memory_holder<int> holder(mgr, raw);
		EXPECT_EQ(holder.get(), raw);
		EXPECT_EQ(holder[0], 42);
		EXPECT_EQ(holder[1], 99);
		EXPECT_EQ(mock_malloc.free_count, 0u);
	}

	EXPECT_EQ(mock_malloc.free_count, 1u);
	EXPECT_EQ(mock_malloc.last_freed, expected_ptr);
}

TEST(MemoryTest, MemoryHolderNullDoesNotFree)
{
	MockMalloc mock_malloc;
	opc::memory_manager mgr(&mock_malloc);
	{
		opc::memory_holder<int> holder(mgr);
		EXPECT_EQ(holder.get(), nullptr);
	}
	EXPECT_EQ(mock_malloc.free_count, 0u);
}

TEST(ItemDataTest, DefaultAndErrorConstructors)
{
	opc::item::data empty;
	EXPECT_EQ(empty.value.vt, VT_EMPTY);

	opc::item::data err_data(E_FAIL);
	EXPECT_EQ(err_data.value.vt, VT_EMPTY);
	EXPECT_EQ(err_data.error, E_FAIL);
}

TEST(ItemDataTest, CopiesVariantAndMetadata)
{
	FILETIME ft{};
	ft.dwLowDateTime = 12345;
	ft.dwHighDateTime = 67890;

	VARIANT src;
	VariantInit(&src);
	src.vt = VT_BSTR;
	src.bstrVal = SysAllocString(L"sensor_ok");

	opc::item::data data(ft, OPC_QUALITY_GOOD, src, S_OK);
	VariantClear(&src);

	EXPECT_EQ(data.timestamp.dwLowDateTime, 12345u);
	EXPECT_EQ(data.timestamp.dwHighDateTime, 67890u);
	EXPECT_EQ(data.quality, OPC_QUALITY_GOOD);
	EXPECT_EQ(data.error, S_OK);
	ASSERT_EQ(data.value.vt, VT_BSTR);
	EXPECT_STREQ(data.value.bstrVal, L"sensor_ok");
}

TEST(ItemDataTest, SetFromOpcItemState)
{
	OPCITEMSTATE state{};
	state.hClient = 1;
	state.ftTimeStamp.dwLowDateTime = 555;
	state.ftTimeStamp.dwHighDateTime = 777;
	state.wQuality = OPC_QUALITY_GOOD;
	VariantInit(&state.vDataValue);
	state.vDataValue.vt = VT_I4;
	state.vDataValue.lVal = 1337;

	opc::item::data data;
	data.set(state);
	VariantClear(&state.vDataValue);

	EXPECT_EQ(data.timestamp.dwLowDateTime, 555u);
	EXPECT_EQ(data.timestamp.dwHighDateTime, 777u);
	EXPECT_EQ(data.quality, OPC_QUALITY_GOOD);
	ASSERT_EQ(data.value.vt, VT_I4);
	EXPECT_EQ(data.value.lVal, 1337);
}

TEST(ItemDataTest, CopyAndMoveBstrWithoutDoubleFree)
{
	static_assert(std::is_nothrow_default_constructible_v<opc::item::data>);
	static_assert(std::is_copy_constructible_v<opc::item::data>);
	static_assert(std::is_copy_assignable_v<opc::item::data>);
	static_assert(std::is_nothrow_move_constructible_v<opc::item::data>);
	static_assert(std::is_nothrow_move_assignable_v<opc::item::data>);
	static_assert(std::is_nothrow_destructible_v<opc::item::data>);

	FILETIME ft{11, 22};
	VARIANT src;
	VariantInit(&src);
	src.vt = VT_BSTR;
	src.bstrVal = SysAllocString(L"hello_bstr");

	opc::item::data original(ft, OPC_QUALITY_GOOD, src, S_OK);
	VariantClear(&src);

	// Copy construction deep-copies the BSTR.
	opc::item::data copy_ctor(original);
	ASSERT_EQ(copy_ctor.value.vt, VT_BSTR);
	EXPECT_NE(copy_ctor.value.bstrVal, original.value.bstrVal);
	EXPECT_STREQ(copy_ctor.value.bstrVal, L"hello_bstr");
	EXPECT_EQ(copy_ctor.quality, OPC_QUALITY_GOOD);

	// Copy assignment deep-copies and handles self-assignment.
	opc::item::data copy_assign;
	copy_assign = original;
	ASSERT_EQ(copy_assign.value.vt, VT_BSTR);
	EXPECT_NE(copy_assign.value.bstrVal, original.value.bstrVal);
	EXPECT_STREQ(copy_assign.value.bstrVal, L"hello_bstr");

	auto& self_ref = copy_assign;
	copy_assign = self_ref;
	ASSERT_EQ(copy_assign.value.vt, VT_BSTR);
	EXPECT_STREQ(copy_assign.value.bstrVal, L"hello_bstr");

	// Move construction transfers ownership and empties source.
	opc::item::data moved_ctor(std::move(copy_ctor));
	ASSERT_EQ(moved_ctor.value.vt, VT_BSTR);
	EXPECT_STREQ(moved_ctor.value.bstrVal, L"hello_bstr");
	EXPECT_EQ(copy_ctor.value.vt, VT_EMPTY);

	// Move assignment transfers ownership and empties source.
	opc::item::data moved_assign;
	moved_assign = std::move(moved_ctor);
	ASSERT_EQ(moved_assign.value.vt, VT_BSTR);
	EXPECT_STREQ(moved_assign.value.bstrVal, L"hello_bstr");
	EXPECT_EQ(moved_ctor.value.vt, VT_EMPTY);
}
