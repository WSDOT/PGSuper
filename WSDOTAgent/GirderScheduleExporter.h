///////////////////////////////////////////////////////////////////////
// IEPluginExample
// Copyright © 1999-2026  Washington State Department of Transportation
//                        Bridge and Structures Office
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the Alternate Route Open Source License as 
// published by the Washington State Department of Transportation, 
// Bridge and Structures Office.
//
// This program is distributed in the hope that it will be useful, but 
// distribution is AS IS, WITHOUT ANY WARRANTY; without even the implied 
// warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See 
// the Alternate Route Open Source License for more details.
//
// You should have received a copy of the Alternate Route Open Source 
// License along with this program; if not, write to the Washington 
// State Department of Transportation, Bridge and Structures Office, 
// P.O. Box  47340, Olympia, WA 98503, USA or e-mail 
// Bridge_Support@wsdot.wa.gov
///////////////////////////////////////////////////////////////////////

// PGSuperExporter.h : Declaration of the CPGSuperExporter
#pragma once

#include <Plugins\PGSuperIEPlugin.h>
#include <EAF\ComponentObject.h>
#include <MfcTools/ExcelWrapper.h>
#include <EAF/AutoProgress.h>
#include "GirderScheduleData.h"

class CGirderScheduleExporter : public WBFL::EAF::ComponentObject,
	public PGS::IDataExporter
{
public:
	CGirderScheduleExporter();

	STDMETHOD(Init)(UINT nCmdID) override;
	CString GetMenuText() const override;
	HBITMAP GetBitmapHandle() const override;
	CString GetCommandHintText() const override;
	HRESULT Export(std::shared_ptr<WBFL::EAF::Broker> pBroker) override;

private:

	struct ScheduleHeaderInfo
	{
		ColumnIndexType colIdx;
		ColumnIndexType colSpan; 
		RowIndexType rowIdx;
		RowIndexType rowSpan; 
		Float64 orientation;
		CString strValue;
	};

	struct WarningInfo {
		CString msg;
		CString prop; // e.g., "Color" or "ColorIndex"
		VARIANT var;
		WarningInfo(const CString& m, const CString& p, long rgb) : msg(m), prop(p) {
			VariantInit(&var); var.vt = VT_I4; var.lVal = rgb;
		}
		WarningInfo(const CString& m, const CString& p, short idx) : msg(m), prop(p) {
			VariantInit(&var); var.vt = VT_I2; var.iVal = idx;
		}
		WarningInfo(const CString& m, const CString& p, const VARIANT& v) : msg(m), prop(p) {
			VariantInit(&var); VariantCopy(&var, const_cast<VARIANT*>(&v));
		}
		~WarningInfo() { VariantClear(&var); }
	};

	std::vector<std::map<Float64, ConfigStrandFillVector>> m_debond_schedule;

	void AddDesignerNudges();

	void NormalizeCamber(std::shared_ptr<WBFL::EAF::Broker> pBroker);


	CString GetColumnLabel(ColumnIndexType colIdx);
	void SetColumnHeader(_Worksheet* worksheet, ColumnIndexType colIdx, ColumnIndexType colSpan, 
		RowIndexType rowIdx, RowIndexType rowSpan, Float64 orientation, CString strValue);
	template <typename T>
	void SetColumnData(_Worksheet* pWorksheet, ColumnIndexType colIdx, RowIndexType rowIdx, T tValue);
	bool DoesFileExist(const CString& filname);
	bool IsSameGeometry(const CGirderScheduleData& a, const CGirderScheduleData& b);
	bool CommitExcel(_Application& excel, Worksheets& worksheets, LPCTSTR strFilename);

	CBitmap m_Bitmap;

	std::vector<ScheduleHeaderInfo> m_HeaderInfo;

	std::vector<CString> m_current_row_data;
	std::vector<CString> m_previous_row_data;

	std::vector<CGirderScheduleData> m_schedule_data;

	GirderIndexType m_last_same_gdrID;

	std::vector<WarningInfo> m_warnings;
	std::vector<WarningInfo> m_optimizations;
};
