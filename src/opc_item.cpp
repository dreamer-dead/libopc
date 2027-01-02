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
	item::item(LPCWSTR name, bool active, group& g) : owner_(g), name_(make_item_name_buffer(name))
	{
		client_ = OPCHANDLE(intptr_t(this));

		OPCITEMDEF itemDef;
		itemDef.szItemID = name_.data();
		itemDef.szAccessPath = nullptr;
		itemDef.bActive = active ? TRUE : FALSE;
		itemDef.hClient = client_;
		itemDef.dwBlobSize = 0;
		itemDef.pBlob = nullptr;
		itemDef.vtRequestedDataType = VT_EMPTY;

		cotask_holder<HRESULT> itemResult;
		cotask_holder<OPCITEMRESULT> itemDetails;
		HRESULT result = owner_.item_mgt()->AddItems(1, &itemDef, itemDetails.addr(), itemResult.addr());
		if (FAILED(result))
		{
			DWPRINT(L"item::item( %s ) failed! HR = 0x%x\n", name, result);

			throw opc_exception(result, OLESTR("Failed to add item"));
		}

		DWPRINT(L"item::item( %s ) created! hClient = 0x%X\n", name, itemDef.hClient);

		cotask_holder<BYTE> blobHolder(itemDetails[0].pBlob);
		if (FAILED(itemResult[0]))
		{
			throw opc_exception(itemResult[0], OLESTR("Failed to add item"));
		}

		handle_ = itemDetails[0].hServer;
		data_type_ = itemDetails[0].vtCanonicalDataType;
		access_rights_ = itemDetails[0].dwAccessRights;
	}

	item::data::data(const FILETIME& time, WORD qual, const VARIANT& val, HRESULT err)
	    : ftTimeStamp(time), wQuality(qual), error(err)
	{
		VariantInit(&vDataValue);
		HRESULT result = VariantCopy(&vDataValue, &val);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("VarCopy failed"));
		}
	}

	item::data::data(const data& other) : ftTimeStamp(other.ftTimeStamp), wQuality(other.wQuality), error(other.error)
	{
		VariantInit(&vDataValue);
		HRESULT result = VariantCopy(&vDataValue, &other.vDataValue);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("VarCopy failed"));
		}
	}

	item::data& item::data::operator=(const data& other)
	{
		if (this != &other)
		{
			HRESULT result = VariantCopy(&vDataValue, &other.vDataValue);
			if (FAILED(result))
			{
				throw opc_exception(result, OLESTR("VarCopy failed"));
			}

			ftTimeStamp = other.ftTimeStamp;
			wQuality = other.wQuality;
			error = other.error;
		}
		return *this;
	}

	item::data::data(data&& other) noexcept
	    : ftTimeStamp(other.ftTimeStamp), wQuality(other.wQuality), vDataValue(other.vDataValue), error(other.error)
	{
		VariantInit(&other.vDataValue);
	}

	item::data& item::data::operator=(data&& other) noexcept
	{
		if (this != &other)
		{
			VariantClear(&vDataValue);
			ftTimeStamp = other.ftTimeStamp;
			wQuality = other.wQuality;
			vDataValue = other.vDataValue;
			error = other.error;
			VariantInit(&other.vDataValue);
		}
		return *this;
	}

	void item::data::set(const OPCITEMSTATE& itemState)
	{
		HRESULT result = VariantCopy(&vDataValue, &itemState.vDataValue);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("VarCopy failed"));
		}

		ftTimeStamp = itemState.ftTimeStamp;
		wQuality = itemState.wQuality;
	}

	void item::data::set(const FILETIME& time, WORD qual, const VARIANT& val)
	{
		HRESULT result = VariantCopy(&vDataValue, &val);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("VarCopy failed"));
		}

		ftTimeStamp = time;
		wQuality = qual;
	}

	void item::read(data& v, OPCDATASOURCE source)
	{
		cotask_holder<HRESULT> itemResult;
		cotask_holder<OPCITEMSTATE> itemState;

		HRESULT result = owner_.sync_io()->Read(source, 1, &handle_, itemState.addr(), itemResult.addr());
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("Read failed"));
		}

		if (FAILED(itemResult[0]))
		{
			throw opc_exception(itemResult[0], OLESTR("Read failed"));
		}

		v.set(itemState[0]);

		VariantClear(&itemState[0].vDataValue);
	}
} // namespace opc
