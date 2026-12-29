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

// PGSuperExporter.cpp : Implementation of CPGSuperExporter
#include "stdafx.h"
#include "GirderScheduleExporter.h"
#include <AgentTools.h>
#include <IFace/Project.h>
#include <IFace/Bridge.h>
#include <IFace/Artifact.h>
#include <IFace/AnalysisResults.h>
#include <IFace/Intervals.h>
#include <IFace/PointOfInterest.h>
#include <IFace\GirderHandling.h>
#include <PsgLib\BridgeDescription2.h>
#include <PgsExt\GirderArtifact.h>
#include <EAF\EAFApp.h>
#include <EAF\EAFDisplayUnits.h>
#include <psgLib\SpecLibraryEntry.h>
#include <psgLib/CreepCriteria.h>
#include <psgLib/LimitsCriteria.h>
#include <psgLib/SlabOffsetCriteria.h>
#include <psgLib/GirderLibraryEntry.h>
#include <Plugins/BeamFamilyCLSID.h>
#include "GirderScheduleDimensions.h"
#include <psgLib/PGSExceptions.h>

using namespace WBFL::Reporter;



CGirderScheduleExporter::CGirderScheduleExporter()
{
}

void CGirderScheduleExporter::Init(UINT nCmdID)
{
}

CString CGirderScheduleExporter::GetMenuText() const
{
    return CString("WSDOT Girder Schedule to Excel File");
}

HBITMAP CGirderScheduleExporter::GetBitmapHandle() const
{
    return m_Bitmap;
}

CString CGirderScheduleExporter::GetCommandHintText() const
{
    return CString("Status line hint text\nTool tip text");
}

// Some constants to make the IDispatch calls easier
COleVariant ovOptional((long)DISP_E_PARAMNOTFOUND, VT_ERROR);  // optional parameter
COleVariant ovTrue((short)TRUE); // true
COleVariant ovFalse((short)FALSE); // false

bool CGirderScheduleExporter::CommitExcel(_Application& excel, Worksheets& worksheets, LPCTSTR strFilename)
{
    // save the spreadsheet
    _Worksheet ws;
    TRY
    {
       ws = worksheets.GetItem(COleVariant(1L));
       ws.SaveAs(strFilename,ovOptional,ovOptional,ovOptional,ovOptional,ovOptional,ovOptional,ovOptional,ovOptional,ovOptional);
    }
        CATCH(COleDispatchException, pException)
    {
        return FALSE;
    }
    END_CATCH

        // select the first worksheet
        ws.Select(ovTrue);

    // show Excel
    excel.SetVisible(TRUE);

    return TRUE;
}

bool CGirderScheduleExporter::DoesFileExist(const CString& filename)
{
    if (filename.IsEmpty())
        return false;
    else
    {
        CFileFind finder;
        BOOL is_file;
        is_file = finder.FindFile(filename);
        return (is_file != 0);
    }
}

// Values that don't apply to a girder are the same as each other, and as zero
static bool IsSame(const std::optional<Float64>& a, const std::optional<Float64>& b, Float64 tol = 1.0e-5)
{
    return IsEqual(a.value_or(0.0), b.value_or(0.0), tol);
}

bool CGirderScheduleExporter::IsSameGeometry(const CGirderScheduleData& a, const CGirderScheduleData& b)
    {
        // Same series
        if (_tcsicmp(a.girderSeries.c_str(), b.girderSeries.c_str()) != 0)
            return false;

        const auto& tol = WBFL::Units::ConvertToSysUnits(0.125, WBFL::Units::Measure::Inch);

        if (!IsEqual(a.planLength, b.planLength, tol)) return false;

        // Basic geometric properties
        if (!IsSame(a.topWidth, b.topWidth, tol)) return false;
        if (!IsSame(a.Hg, b.Hg, tol)) return false;
        if (!IsEqual(a.nVoids, b.nVoids)) return false;
        if (!IsEqual(a.extVoidDiameter, b.extVoidDiameter, tol)) return false;
        if (!IsEqual(a.intVoidDiameter, b.intVoidDiameter, tol)) return false;
        for (auto end : { pgsTypes::metStart, pgsTypes::metEnd })
        {
            if (!IsSame(a.bearingDistance[end], b.bearingDistance[end], tol)) return false;
            if (!IsEqual(a.skewAngle[end], b.skewAngle[end], tol)) return false;
        }

        return true;
    };

void CGirderScheduleExporter::AddDesignerNudges()
{


    auto same_rebar =
        [&](const CGirderScheduleData& a, const CGirderScheduleData& b) -> bool
        {
            // stirrup height (H1)
            if (!IsSame(a.stirrupHeight[pgsTypes::metStart], b.stirrupHeight[pgsTypes::metStart])) return false;
            if (!IsSame(a.stirrupHeight[pgsTypes::metEnd], b.stirrupHeight[pgsTypes::metEnd])) return false;

            //shear reinforcement
            for (std::size_t i = 0; i < a.stirrupZones.size(); i++)
            {
                const auto& zone_a = a.stirrupZones[i];
                const auto& zone_b = b.stirrupZones[i];
                if (!IsEqual(zone_a.length, zone_b.length) || !IsEqual(zone_a.spacing, zone_b.spacing) || zone_a.barSize != zone_b.barSize) return false;
            }

            //longitudinal reinforcement
            if (!a.topBars.empty() && !b.topBars.empty())
            {
                if (a.topBars != b.topBars || a.bottomBars != b.bottomBars) return false;
            }

            return true;
        };


    auto same_shipping =
        [&](const CGirderScheduleData& a, const CGirderScheduleData& b) -> bool
        {
            if (!IsSame(a.liftingLoopLocation, b.liftingLoopLocation)) return false;
            if (!IsSame(a.trailingOverhang, b.trailingOverhang)) return false;
            if (!IsSame(a.leadingOverhang, b.leadingOverhang)) return false;
            if (!IsSame(a.rollStiffness, b.rollStiffness)) return false;
            if (!IsSame(a.wheelSpacing, b.wheelSpacing)) return false;
            return true;
        };



    // add designer nudges to consider unifying girders
    for (int i = 0; i < m_schedule_data.size(); ++i)
    {
        const auto& girder_i = m_schedule_data[i];

        for (int j = i + 1; j < m_schedule_data.size(); ++j)
        {
            const auto& girder_j = m_schedule_data[j];

            // Only care about pairs with exact same basic geometry
            if (!IsSameGeometry(girder_i, girder_j))
                continue;

            // Permanent strand count differs by <= 2
            StrandIndexType total_i = girder_i.Ns + girder_i.Nh;
            StrandIndexType total_j = girder_j.Ns + girder_j.Nh;

            StrandIndexType diff = static_cast<StrandIndexType>(
                std::abs(static_cast<long>(total_i) -
                    static_cast<long>(total_j)));

            if (diff > 0 && diff <= 2)
            {
                CString msg;
                msg.Format(
                    _T("%s and %s have the same basic geometry but permanent strand counts differ by %d. "
                        "Consider using the higher count for both girders if the design is acceptable."),
                    GIRDER_LABEL(girder_i.girderKey), GIRDER_LABEL(girder_j.girderKey), diff
                );

                VARIANT var;
                VariantInit(&var);
                var.vt = VT_I4;
                var.lVal = RGB(0, 0, 0);
                m_optimizations.emplace_back(msg, _T("Color"), var);
            }

            // Temporary strand count differs by <= 2
            StrandIndexType t_diff = static_cast<StrandIndexType>(
                std::abs(static_cast<long>(girder_i.Nt) -
                    static_cast<long>(girder_j.Nt)));

            if (diff == 0 && t_diff > 0 && t_diff <= 2)
            {
                CString msg;
                msg.Format(
                    _T("%s and %s have the same basic geometry and permanent strand count but temporary strand counts differ by %d. "
                        "Consider using the higher count for both girders if the design is acceptable."),
                    GIRDER_LABEL(girder_i.girderKey), GIRDER_LABEL(girder_j.girderKey), t_diff
                );

                VARIANT var;
                VariantInit(&var);
                var.vt = VT_I4;
                var.lVal = RGB(0, 0, 0);
                m_optimizations.emplace_back(msg, _T("Color"), var);
            }

            // extended strand count differs by <= 2
            StrandIndexType l_diff = static_cast<StrandIndexType>(
                std::abs(static_cast<long>(girder_i.extendedStrands[pgsTypes::metStart].size()) -
                    static_cast<long>(girder_j.extendedStrands[pgsTypes::metStart].size())));

            StrandIndexType r_diff = static_cast<StrandIndexType>(
                std::abs(static_cast<long>(girder_i.extendedStrands[pgsTypes::metEnd].size()) -
                    static_cast<long>(girder_j.extendedStrands[pgsTypes::metEnd].size())));

            if (!girder_i.bIsSlab && diff == 0 && t_diff == 0 && l_diff > 0 && l_diff <= 2 && r_diff > 0 && r_diff <= 2)
            {
                CString msg;
                msg.Format(
                    _T("%s and %s have the same basic geometry and total strand count but extended strand counts on either side differ by %d. "
                        "Consider using the same count for both girders if the design is acceptable."),
                    GIRDER_LABEL(girder_i.girderKey), GIRDER_LABEL(girder_j.girderKey), l_diff
                );

                VARIANT var;
                VariantInit(&var);
                var.vt = VT_I4;
                var.lVal = RGB(0, 0, 0);
                m_optimizations.emplace_back(msg, _T("Color"), var);
            }


            if (!same_rebar(girder_i, girder_j))
            {
                CString msg;
                msg.Format(
                    _T("%s and %s have the same basic geometry but but have different rebar configurations. "
                        "Consider using the same rebar configuration for both girders if the design is acceptable."),
                    GIRDER_LABEL(girder_i.girderKey), GIRDER_LABEL(girder_j.girderKey)
                );

                VARIANT var;
                VariantInit(&var);
                var.vt = VT_I4;
                var.lVal = RGB(0, 0, 0);
                m_optimizations.emplace_back(msg, _T("Color"), var);
            }

            // shipping and handling details
            if (!same_shipping(girder_i, girder_j))
            {
                CString msg;
                msg.Format(
                    _T("%s and %s have the same basic geometry, but differ in shipping and handling details. "
                        "Consider using the same shipping and handling details if the design is acceptable."),
                    GIRDER_LABEL(girder_i.girderKey), GIRDER_LABEL(girder_j.girderKey)
                );

                VARIANT var;
                VariantInit(&var);
                var.vt = VT_I4;
                var.lVal = RGB(0, 0, 0);
                m_optimizations.emplace_back(msg, _T("Color"), var);
            }

        }
    }
}


void CGirderScheduleExporter::NormalizeCamber(std::shared_ptr<WBFL::EAF::Broker> pBroker)
{
    const auto tol = WBFL::Units::ConvertToSysUnits(0.125, WBFL::Units::Measure::Inch);

    int chainStart = 0;
    int firstMatchedPrevIdx = -1; // first row that matched its previous row in the current chain

    auto in_same_chain = [&](int i, int j)
        {
            const auto& a = m_schedule_data[i];
            const auto& b = m_schedule_data[j];

            // only chain if they are the same basic girder
            if (!IsSameGeometry(a, b)) return false;

			Float64 Ci = RoundOff(a.screedCamber.value_or(0.0), tol);
			Float64 Cj = RoundOff(b.screedCamber.value_or(0.0), tol);
            if (!IsLE(abs(Ci - Cj), tol)) return false;
            Float64 D40i = RoundOff(a.lowerBoundCamber, tol);
            Float64 D40j = RoundOff(b.lowerBoundCamber, tol);
            if (!IsLE(abs(D40i - D40j), tol)) return false;
            Float64 D120i = RoundOff(a.upperBoundCamber, tol);
            Float64 D120j = RoundOff(b.upperBoundCamber, tol);
            if (!IsLE(abs(D120i - D120j), tol)) return false;

            GET_IFACE2(pBroker, IEAFDisplayUnits, pDisplayUnits);
            INIT_FRACTIONAL_LENGTH_PROTOTYPE(gdim, IS_US_UNITS(pDisplayUnits), 8, RoundUp, pDisplayUnits->GetComponentDimUnit(), true, true);

            VARIANT var;
            VariantInit(&var);
            var.vt = VT_I4;
            var.lVal = RGB(0, 0, 0);
            CString strValue;

            if (!IsEqual(a.screedCamber.value_or(0.0), b.screedCamber.value_or(0.0), 0.00001))
            {
                gdim.SetValue(abs(a.screedCamber.value_or(0.0) - b.screedCamber.value_or(0.0)));
                const auto& val = gdim.GetValue(true);
                strValue.Format(_T("%s and %s are nearly identical except that the Screed Camber (C) differs by %f %s. The maximum C is used so girders can be normalized."),
                    GIRDER_LABEL(a.girderKey), GIRDER_LABEL(b.girderKey), val, gdim.GetUnitTag().c_str());
                m_warnings.emplace_back(strValue, _T("Color"), var);
            }

            if (!IsEqual(a.lowerBoundCamber, b.lowerBoundCamber, 0.00001))
            {
				gdim.SetValue(abs(a.lowerBoundCamber - b.lowerBoundCamber));
				const auto& val = gdim.GetValue(true);
                strValue.Format(_T("%s and %s are nearly identical except that the Lower Bound Camber (D40) differs by %f %s. The maximum D40 is used so girders can be normalized."),
                    GIRDER_LABEL(a.girderKey), GIRDER_LABEL(b.girderKey), val, gdim.GetUnitTag().c_str());
                m_warnings.emplace_back(strValue, _T("Color"), var);
            }

            if (!IsEqual(a.upperBoundCamber, b.upperBoundCamber, 0.00001))
            {
				gdim.SetValue(abs(a.upperBoundCamber - b.upperBoundCamber));
                const auto& val = gdim.GetValue(true);
                strValue.Format(_T("%s and %s are nearly identical except that the Upper Bound Camber (D120) differs by %f %s. The maximum D120 is used so girders can be normalized."),
                    GIRDER_LABEL(a.girderKey), GIRDER_LABEL(b.girderKey), val, gdim.GetUnitTag().c_str());
                m_warnings.emplace_back(strValue, _T("Color"), var);
            }

            return true;
        };

    const int n = static_cast<int>(m_schedule_data.size());
    for (int i = 1; i <= n; ++i)
    {
        // consecutive-pair match
        const bool pairMatches = (i < n) && in_same_chain(i - 1, i);

        // remember the first row that matched its previous row in this chain
        if (pairMatches && firstMatchedPrevIdx == -1)
            firstMatchedPrevIdx = i - 1;

        // chain continues if either the immediate previous matches,
        // or this row matches the first row that previously matched its previous row
        const bool chainContinues =
            (i < n) && (pairMatches || (firstMatchedPrevIdx != -1 && in_same_chain(firstMatchedPrevIdx, i)));

        if (chainContinues)
        {
            // finalize [chainStart, i)
            Float64 C = m_schedule_data[chainStart].screedCamber.value_or(0.0);
            Float64 D40 = m_schedule_data[chainStart].lowerBoundCamber;
            Float64 D120 = m_schedule_data[chainStart].upperBoundCamber;

            for (int k = chainStart + 1; k <= i; ++k)
            {
                C = max(C, m_schedule_data[k].screedCamber.value_or(0.0));
                D40 = max(D40, m_schedule_data[k].lowerBoundCamber);
                D120 = max(D120, m_schedule_data[k].upperBoundCamber);
            }

            // push the max back onto everyone in the chain
            for (int k = chainStart; k <= i; ++k)
            {
                if (m_schedule_data[k].screedCamber.has_value()) m_schedule_data[k].screedCamber = C;
                m_schedule_data[k].lowerBoundCamber = D40;
                m_schedule_data[k].upperBoundCamber = D120;
            }
        }
        else
        {
            // start a new chain at i
            chainStart = i;
            firstMatchedPrevIdx = -1; // reset remembered first-match index for next chain
        }
    }
}


CString CGirderScheduleExporter::GetColumnLabel(ColumnIndexType colIdx)
{
    CString strLabel((TCHAR)((colIdx % 26) + _T('A')));
    colIdx = ((colIdx - (colIdx % 26)) / 26);
    if (0 < colIdx)
    {
        CString strTemp = strLabel;
        strLabel = GetColumnLabel(colIdx - 1);
        strLabel += strTemp;
    }

    return strLabel;
}

void CGirderScheduleExporter::SetColumnHeader(_Worksheet* pWorksheet, ColumnIndexType colIdx, 
    ColumnIndexType colSpan, RowIndexType rowIdx, RowIndexType rowSpan, Float64 orientation, CString strValue)
{
    CString strCell;
    strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(colIdx), rowIdx + 1, GetColumnLabel(colIdx + colSpan - 1), rowIdx + rowSpan);
    Range cell = pWorksheet->GetRange(COleVariant(strCell), COleVariant(strCell));
    cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
    cell.SetValue2(COleVariant(strValue));
    cell.SetOrientation(COleVariant((short)orientation));
    cell.BorderAround(
        COleVariant((long)1),
        (long)3,
        (long)-4105,
        COleVariant((long)0)
    );
}
template <typename T>
void CGirderScheduleExporter::SetColumnData(_Worksheet* pWorksheet, ColumnIndexType colIdx,
    RowIndexType rowIdx, T tValue)
{
    CString strCell;
    strCell.Format(_T("%s%d"), GetColumnLabel(colIdx), rowIdx + 1);
    Range cell = pWorksheet->GetRange(COleVariant(strCell), COleVariant(strCell));
    CString strValue;
    if constexpr (std::is_convertible_v<T, LPCTSTR>)
        strValue = tValue;
    else if constexpr (std::is_same_v<T, Float64>)
        strValue.Format(_T("%f"), tValue);
    else if constexpr (std::is_convertible_v<T, int>)
        strValue.Format(_T("%d"), tValue);
    else if constexpr (std::is_same_v<T, TimeUnitValue>)
    {
        Float64 v = tValue.GetValue(true);
        strValue.Format(_T("%f"), v);
    }
    else
    {
        strValue = _T("unknown type");
    }

    m_current_row_data.emplace_back(strValue);

    cell.SetValue2(COleVariant(strValue));

    cell.BorderAround(
        COleVariant((long)1),
        (long)3,
        (long)-4105,
        COleVariant((long)0)
    );

}

void CGirderScheduleExporter::Export(std::shared_ptr<WBFL::EAF::Broker> pBroker)
{
    GET_IFACE2(pBroker, IEAFProgress, pProgress);
    GET_IFACE2(pBroker, IEAFDisplayUnits, pDisplayUnits);
    GET_IFACE2(pBroker, IBridgeDescription, pIBridgeDesc);
    const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
    pgsTypes::SupportedDeckType deckType = pBridgeDesc->GetDeckDescription()->GetDeckType();

    WBFL::EAF::AutoProgress ap(pProgress);

    // Get the Excel template file folder
    CEAFApp* pApp = EAFGetApp();
    CString str = pApp->GetAppLocation();

    CString strExcelTemplateFolder;
    if (-1 != str.Find(_T("RegFreeCOM")))
    {
        // application is on a development box
        if (pDisplayUnits->GetUnitMode() == WBFL::EAF::UnitMode::US)
            if (pBridgeDesc->GetSlabOffsetType() != pgsTypes::sotBridge)
               strExcelTemplateFolder = str.Left(2) + CString(_T("\\ARP\\PGSuper\\WSDOTAgent\\Template US Units\\Varied Haunch\\"));
            else
               strExcelTemplateFolder = str.Left(2) + CString(_T("\\ARP\\PGSuper\\WSDOTAgent\\Template US Units\\"));
        else
            if (pBridgeDesc->GetSlabOffsetType() != pgsTypes::sotBridge)
               strExcelTemplateFolder = str.Left(2) + CString(_T("\\ARP\\PGSuper\\WSDOTAgent\\Template SI Units\\Varied Haunch\\"));
            else
               strExcelTemplateFolder = str.Left(2) + CString(_T("\\ARP\\PGSuper\\WSDOTAgent\\Template SI Units\\"));

    }
    else
    {
        // make sure we have a trailing backslash
        if (_T('\\') != str.GetAt(str.GetLength() - 1))
        {
            str += _T("\\");
        }

        if (pDisplayUnits->GetUnitMode() == WBFL::EAF::UnitMode::US)
           if (pBridgeDesc->GetSlabOffsetType() != pgsTypes::sotBridge)
              strExcelTemplateFolder = str + CString(_T("Template US Units\\Varied Haunch\\"));
           else
              strExcelTemplateFolder = str + CString(_T("Template US Units\\"));
        else
           if (pBridgeDesc->GetSlabOffsetType() != pgsTypes::sotBridge)
              strExcelTemplateFolder = str + CString(_T("Template SI Units\\Varied Haunch\\"));
           else
              strExcelTemplateFolder = str + CString(_T("Template SI Units\\"));
    }

    //Set girder data

    GroupIndexType grpHeaderIdx = 0;
    const CGirderGroupData* pGroupHeader = pBridgeDesc->GetGirderGroup(grpHeaderIdx);
    const CSplicedGirderData* pGirderHeader = pGroupHeader->GetGirder(0);
    const GirderLibraryEntry* pGdrLibEntry = pGirderHeader->GetGirderLibraryEntry();
    auto factory = pGdrLibEntry->GetBeamFactory();
    auto girder_name = pGdrLibEntry->GetName();
    CLSID familyCLSID = factory->GetFamilyCLSID();

    bool bIbeam = (familyCLSID == CLSID_WFBeamFamily);
    bool bSlab = (familyCLSID == CLSID_SlabBeamFamily);
    bool bUbeam = (familyCLSID == CLSID_UBeamFamily);
    bool bWFDG = (familyCLSID == CLSID_DeckBulbTeeBeamFamily);

    if (!(bSlab || bUbeam || bWFDG || bIbeam))
    {
        PGS_THROW_UNWIND(ExportFailed, _T("There is no schedule for the selected girder type"));
    }

    // The WFDG template is for deck girders without a structural deck. It is the only one without columns for the "A" dimension and the screed camber.
    const bool bStructuralDeck = !IsNonstructuralDeck(deckType);
    const bool bOneSlabOffset = (pBridgeDesc->GetSlabOffsetType() == pgsTypes::sotBridge);
    const bool bSlabOffsetColumns = !bWFDG || bStructuralDeck || !bOneSlabOffset || girder_name.find(_T("TDG")) != std::_tstring::npos;

    CString strTemplateName;

    if (bWFDG && bSlabOffsetColumns)
        strTemplateName = strExcelTemplateFolder + _T("WFTDG_Girder_Schedule.xltx");
    else if (bWFDG)
        strTemplateName = strExcelTemplateFolder + _T("WFDG_Girder_Schedule.xltx");
    else if (bSlab)
        strTemplateName = strExcelTemplateFolder + _T("Slab_Girder_Schedule.xltx");
    else if (bUbeam)
        strTemplateName = strExcelTemplateFolder + _T("U_Beam_Schedule.xltx");
    else 
        strTemplateName = strExcelTemplateFolder + _T("WF_Girder_Schedule.xltx");


    _Application excel;
    if (!excel.CreateDispatch(_T("Excel.Application")))
    {
        PGS_THROW_UNWIND(ExportFailed, _T("The girder schedule wasn't exported because Microsoft Excel can't be started. Excel files can't be made unless it is installed."));
    }

    // get the spreadsheet setup
    Workbooks workbooks = excel.GetWorkbooks();
    _Workbook workbook = workbooks.Add(COleVariant(strTemplateName)); // creates a new Excel file from the template

    Worksheets worksheets = workbook.GetWorksheets();


    // Format cells
    _Worksheet ws = worksheets.GetItem(COleVariant(1L));
    Range allCells = ws.GetCells();
    COleVariant vCenter((long)-4108, VT_I4);
    allCells.SetHorizontalAlignment(vCenter);

    _Worksheet ws2;
    Range allCells2;

    INIT_UV_PROTOTYPE(StressUnitValue, stress, pDisplayUnits->GetStressUnit(), true);
    INIT_UV_PROTOTYPE(AngleUnitValue, angle, pDisplayUnits->GetAngleUnit(), true);
    INIT_UV_PROTOTYPE(MomentPerAngleUnitValue, spring, pDisplayUnits->GetMomentPerAngleUnit(), true);

    INIT_FRACTIONAL_LENGTH_PROTOTYPE(gdim, IS_US_UNITS(pDisplayUnits), 8, RoundUp, pDisplayUnits->GetComponentDimUnit(), true, true);

    // rounding and text of the dimensions are the same as in the girder schedule report
    GET_IFACE2(pBroker, ISpecification, pSlabOffsetSpec);
    const auto& slab_offset_criteria = pSlabOffsetSpec->GetSlabOffsetCriteria();
    using Dimension = CGirderScheduleDimensions::Dimension;
    const CGirderScheduleDimensions dimensions(IS_US_UNITS(pDisplayUnits), pDisplayUnits->GetComponentDimUnit(), pDisplayUnits->GetSpanLengthUnit(),
        [&slab_offset_criteria](Float64 slabOffset) { return slab_offset_criteria.RoundSlabOffset(slabOffset); }, slab_offset_criteria.SlabOffsetTolerance);

    auto dimension_text = [&](Dimension dimension, Float64 value)
        {
            CString text;
            if (IS_US_UNITS(pDisplayUnits))
            {
                text = dimensions.GetText(dimension, value).c_str();
            }
            else if (dimension == Dimension::PlanLength)
            {
                text = dimensions.GetReportContent(dimension, value).AsString().c_str();
                text.Trim();
            }
            else
            {
                gdim.SetValue(value);
                text.Format(_T("%0.0f %s"), gdim.GetValue(true), gdim.GetUnitTag().c_str());
            }
            return text;
        };




    CComPtr<IAnnotatedDisplayUnitFormatter> pADUF;
    pADUF.CoCreateInstance(CLSID_AnnotatedDisplayUnitFormatter);
    
    GroupIndexType nGroups = pBridgeDesc->GetGirderGroupCount();
    std::vector<CString> vStrandPatterns;
    ConfigStrandFillVector vDebond;

    GET_IFACE2(pBroker, IBridge, pBridge);
    GET_IFACE2(pBroker, IGirder, pIGirder);

    IndexType tf_rows = 0;

    m_schedule_data.clear();
    m_debond_schedule.clear();

    const RowIndexType firstTableRow = (bSlab ? 5 : 4); // after the headings of the template
    IndexType nPrevGirders = 0; // number of girders in all previous spans
    ColumnIndexType lowerBoundCamberColumn = 0;

    for (GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++)
    {
        m_previous_row_data.clear();
        
        GirderIndexType gdrIdx = m_last_same_gdrID = 0;
        const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(grpIdx);
        GirderIndexType nGirders = pGroup->GetGirderCount();
        const RowIndexType firstSpanRow = firstTableRow + nPrevGirders;

        // write data
        for (gdrIdx; gdrIdx < nGirders; gdrIdx++)
        {
            const CGirderKey girderKey(grpIdx, gdrIdx);
            const CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
            const auto rowData = CGirderScheduleData::Create(pBroker, girderKey, familyCLSID, dimensions);

            for (const auto& strandRow : rowData.strandRows)
            {
                if (!strandRow.debondedStrands.empty() &&
                    std::find(m_debond_schedule.begin(), m_debond_schedule.end(), strandRow.debondedStrands) == m_debond_schedule.end())
                {
                    m_debond_schedule.emplace_back(strandRow.debondedStrands);
                }
            }

            m_schedule_data.emplace_back(rowData);

            const COLORREF noteRed = RGB(255, 0, 0);
            const COLORREF noteBlack = RGB(0, 0, 0);
            auto add_note = [&](COLORREF color, const CString& note) { m_warnings.emplace_back(note, _T("Color"), (long)color); };

            CString msg;

            using SagWarning = CGirderScheduleData::SagWarning;
            switch (rowData.sagWarning)
            {
            case SagWarning::None:
                break;

            case SagWarning::FinalCamberDownward:
                msg.Format(_T("%s WARNING: Final camber is downward. The girder may end up with a sag."), GIRDER_LABEL(girderKey));
                add_note(noteRed, msg);
                break;

            case SagWarning::ScreedCamberGreater:
                msg.Format(_T("%s WARNING: Screed camber (C) is greater than the %s camber at time of deck casting, D. The girder may end up with a sag."),
                    GIRDER_LABEL(girderKey), rowData.sagCamberType.c_str());
                add_note(noteRed, msg);
                break;

            case SagWarning::ScreedCamberNearlyEqual:
                msg.Format(_T("%s WARNING: Screed camber (C) is nearly equal to the %s camber at time of deck casting, D. The girder may end up with a sag."),
                    GIRDER_LABEL(girderKey), rowData.sagCamberType.c_str());
                add_note(noteRed, msg);
                break;
            }

            if (rowData.bMightSagAtLowerBoundCamber)
            {
                msg.Format(_T("%s Screed camber (C) is greater than the lower bound camber at time of deck casting (%0.0f%% of D%0.0f). The girder may end up with a sag if the deck is placed at day %0.0f and the actual camber is a lower bound value."),
                    GIRDER_LABEL(girderKey), rowData.lowerBoundCamberFactor * 100, rowData.minDays, rowData.minDays);
                add_note(noteBlack, msg);
            }

            if (!rowData.bCanReportPrestressInformation)
            {
                msg.Format(_T("-Girder %s Prestressing information could not be included in the girder schedule because strand input is not consistent with the standard WSDOT details."),
                    GIRDER_LABEL(girderKey));
                add_note(noteBlack, msg);
            }

            if (rowData.debondResult == DEBOND_ERROR_SYMMETRIC)
            {
                msg.Format(_T("-Girder %s Debonding must be symmetric for this girder schedule."), GIRDER_LABEL(girderKey));
                add_note(noteBlack, msg);
            }

            if (rowData.stirrupResult < 0)
            {
                msg.Format(_T("-Girder %s %s"), GIRDER_LABEL(girderKey), rowData.GetStirrupMessage().c_str());
                add_note(noteBlack, msg);
            }

            if (!rowData.bHasHaulTruck)
            {
                msg.Format(_T("-Girder %s Shipping analysis not performed."), GIRDER_LABEL(girderKey));
                add_note(noteBlack, msg);
            }

            SegmentIndexType segIdx = 0;

            SegmentIndexType nSegments = pGirder->GetSegmentCount();

            for (segIdx; segIdx < nSegments; segIdx++)
            {
                const auto& segmentKey = CSegmentKey(girderKey, segIdx);

                const auto topFlangeThicknesses = CGirderScheduleData::GetTopFlangeThicknesses(pBroker, segmentKey);
                if (!topFlangeThicknesses.empty())
                {
                    IndexType cdx = 1;

                    tf_rows++;

                    if (tf_rows == 1)
                    {

                        ws2 = worksheets.GetItem(COleVariant(2L));
                        allCells2 = ws2.GetCells();
                        allCells2.SetHorizontalAlignment(vCenter);
                        allCells2.SetVerticalAlignment(vCenter);


                        ///top flange thickening table
                        const std::vector<ScheduleHeaderInfo>& headerInfo =
                        {
                            {0, 1, 0, 3, 0, _T("SEGMENT")},
                            {1, 11, 0, 1, 0, _T("TOP FLANGE THICKNESS, TF")},
                            {1, 11, 1, 1, 0, _T("SEG. 10TH PT.")}
                        };

                        int nFlangeThicknessHeadings = 2;



                        IndexType idx = 0;

                        for (const auto& info : headerInfo)
                        {
                            CString strCell;
                            strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(info.colIdx), info.rowIdx + 1, GetColumnLabel(info.colIdx + info.colSpan - 1), info.rowIdx + info.rowSpan);
                            Range cell = ws2.GetRange(COleVariant(strCell), COleVariant(strCell));
                            cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
                            cell.SetValue2(COleVariant(info.strValue));
                            cell.BorderAround(
                                COleVariant((long)1),
                                (long)3,
                                (long)-4105,
                                COleVariant((long)0)
                            );


                            COleDispatchDriver font(cell.GetFont(), FALSE);

                            if (idx == 1)
                            {
                                font.SetProperty(0x60, VT_BOOL, TRUE);
                                font.SetProperty(0x68, VT_R8, 32.0);
                            }

                            idx++;

                        }

                        for (const auto& tf : topFlangeThicknesses)
                        {
                            if (tf.IsBearing())
                                SetColumnData(&ws2, cdx++, 2, _T("\u2104 Brg."));
                            else
                                SetColumnData(&ws2, cdx++, 2, tf.GetLocation());
                        }

                    }

                    SetColumnData(&ws2, 0, 2 + tf_rows, SEGMENT_LABEL(segmentKey));

                    cdx = 1;
                    for (const auto& tf : topFlangeThicknesses)
                    {
                        for (auto thickness : tf.thickness)
                        {
                            SetColumnData(&ws2, cdx++, 2 + tf_rows, dimension_text(Dimension::TopFlangeThickness, thickness));
                        }
                    }

                }
            }

        } // gdrIdx

        NormalizeCamber(pBroker);
        
        //write to Excel
        for (gdrIdx = 0; gdrIdx < nGirders; gdrIdx++)
        {
            m_current_row_data.clear();

            const auto& rowData = m_schedule_data[nPrevGirders + gdrIdx];
            const RowIndexType tableRow = firstSpanRow + gdrIdx;

            ColumnIndexType col = 0;

            ++col;

            CString strValue;

            auto set_dimension = [&](Dimension dimension, const std::optional<Float64>& value, LPCTSTR strNone = _T("-"))
                {
                    SetColumnData(&ws, ++col, tableRow, value.has_value() ? dimension_text(dimension, value.value()) : CString(strNone));
                };

            //Set Girder Series or Height and Width
            if (!bSlab)
            {
                SetColumnData(&ws, ++col, tableRow, rowData.girderSeries.c_str());

                if (bWFDG)
                {
                    set_dimension(Dimension::TopFlangeWidth, rowData.topWidth);
                }
            }
            else
            {
                set_dimension(Dimension::GirderHeight, rowData.Hg);
                set_dimension(Dimension::GirderWidth, rowData.topWidth);
            }

            //Set Plan Length
            set_dimension(Dimension::PlanLength, rowData.planLength);

            //int. diaphragm type or voids
            if (!bSlab)
            {
                if (!bWFDG && !bUbeam)
                {
                    SetColumnData(&ws, ++col, tableRow, _T("-"));
                }
                SetColumnData(&ws, ++col, tableRow, _T("-"));
            }
            else
            {
                SetColumnData(&ws, ++col, tableRow, rowData.nVoids);
                strValue = (rowData.extVoidDiameter == 0 ? CString(_T("-")) : dimension_text(Dimension::VoidDiameter, rowData.extVoidDiameter));
                if (rowData.intVoidDiameter != 0)
                {
                    const CString strExt = strValue;
                    const CString strInt = dimension_text(Dimension::VoidDiameter, rowData.intVoidDiameter);
                    strValue.Format(_T("Ext: %s Int: %s"), strExt.GetString(), strInt.GetString());
                }

                SetColumnData(&ws, ++col, tableRow, strValue);
            }

            SetColumnData(&ws, ++col, tableRow, _T("-"));
            SetColumnData(&ws, ++col, tableRow, _T("-"));

            angle.SetValue(rowData.skewAngle[pgsTypes::metStart]);
            const auto& ft1 = angle.GetValue(true);
            strValue.Format(_T("%0.0f"), ft1);
            SetColumnData(&ws, ++col, tableRow, strValue);
            angle.SetValue(rowData.skewAngle[pgsTypes::metEnd]);
            const auto& ft2 = angle.GetValue(true);
            strValue.Format(_T("%0.0f"), ft2);
            SetColumnData(&ws, ++col, tableRow, strValue);

            if (!bSlab)
            {
                // P1 & P2, "-" at continuous and integral piers
                set_dimension(Dimension::BearingDistance, rowData.bearingDistance[pgsTypes::metStart]);
                set_dimension(Dimension::BearingDistance, rowData.bearingDistance[pgsTypes::metEnd]);
            }

            stress.SetValue(rowData.fc);
            const auto& fc = stress.GetValue(true);
            strValue.Format(_T("%0.1f"), fc);
            SetColumnData(&ws, ++col, tableRow, strValue);

            stress.SetValue(rowData.fci);
            const auto& fci = stress.GetValue(true);
            strValue.Format(_T("%0.1f"), fci);
            SetColumnData(&ws, ++col, tableRow, strValue);


            // the pattern of extended strands, and the column after it
            auto set_extended_strands = [&](const ConfigStrandFillVector& strands)
                {
                    if (strands.empty())
                    {
                        SetColumnData(&ws, ++col, tableRow, _T("-"));
                    }
                    else
                    {
                        CString pattern;
                        for (auto strandIdx : strands)
                        {
                            CString strand;
                            strand.Format(_T("%s%d"), pattern.IsEmpty() ? _T("") : _T(", "), (int)(strandIdx + 1));
                            pattern += strand;
                        }

                        auto it = std::find(vStrandPatterns.begin(), vStrandPatterns.end(), pattern);
                        const auto idx = std::distance(vStrandPatterns.begin(), it);
                        if (it == vStrandPatterns.end())
                        {
                            vStrandPatterns.emplace_back(pattern);
                        }
                        SetColumnData(&ws, ++col, tableRow, GetColumnLabel(idx));
                    }
                    SetColumnData(&ws, ++col, tableRow, _T("-"));
                };

            //set number of strands

            if (rowData.bCanReportPrestressInformation)
            {

                if (!bSlab)
                {

                    if (rowData.nDebonded != 0)
                    {
                        if (std::find(vDebond.begin(), vDebond.end(), rowData.nDebonded) == vDebond.end())
                        {
                            vDebond.emplace_back(rowData.nDebonded);
                        }

                        auto it = std::find(vDebond.begin(), vDebond.end(), rowData.nDebonded);
                        IndexType idx = std::distance(vDebond.begin(), it);

                        CString strAsterisks;
                        for (int i = 0; i < idx + 1; ++i)
                        {
                            strAsterisks += _T('*');
                        }
                        strValue.Format(_T("%d%s"), rowData.Ns, strAsterisks);
                        SetColumnData(&ws, ++col, tableRow, strValue);
                    }
                    else
                    {
                        SetColumnData(&ws, ++col, tableRow, rowData.Ns);
                    }

                    SetColumnData(&ws, ++col, tableRow, rowData.Nh);

                    SetColumnData(&ws, ++col, tableRow, rowData.Nt);

                }
                else
                {

                    for (RowIndexType rowIdx = 0; rowIdx < rowData.strandRows.size(); rowIdx++)
                    {
                        const auto& strandRow = rowData.strandRows[rowIdx];
                        SetColumnData(&ws, ++col, tableRow, strandRow.nStrands);

                        if (rowIdx <= 1)
                        {
                            set_extended_strands(strandRow.extendedStrands);

                            if (strandRow.debondedStrands.empty())
                            {
                                SetColumnData(&ws, ++col, tableRow, _T("-"));
                            }
                            else
                            {
                                auto it = std::find(m_debond_schedule.begin(), m_debond_schedule.end(), strandRow.debondedStrands);
                                SetColumnData(&ws, ++col, tableRow, GetColumnLabel(std::distance(m_debond_schedule.begin(), it)));
                            }
                        }
                        else
                        {
                            SetColumnData(&ws, ++col, tableRow, rowData.Nt);
                        }

                    }

                }

            }
            else
            {
                // number of straight, harped and temporary strands, or for slabs the columns of the strand rows
                const int nStrandColumns = (bSlab ? 10 : 3);
                for (int i = 0; i < nStrandColumns; i++)
                {
                    SetColumnData(&ws, ++col, tableRow, _T("-"));
                }
            }

            if (!bSlab)
            {
                set_dimension(Dimension::StrandLocation, rowData.E, _T("N/A"));
                set_dimension(Dimension::StrandLocation, rowData.Fcl, _T("N/A"));
                set_dimension(Dimension::StrandLocation, rowData.Fo, _T("N/A"));

                //strand extensions
                set_extended_strands(rowData.extendedStrands[pgsTypes::metStart]);
                set_extended_strands(rowData.extendedStrands[pgsTypes::metEnd]);
            }

            if (bSlabOffsetColumns)
            {
                set_dimension(Dimension::SlabOffset, rowData.slabOffset[pgsTypes::metStart]);
                if (!bOneSlabOffset)
                {
                    set_dimension(Dimension::SlabOffset, rowData.slabOffset[pgsTypes::metEnd]);
                }

                set_dimension(Dimension::Camber, rowData.screedCamber);
            }

            lowerBoundCamberColumn = col + 1;
            set_dimension(Dimension::Camber, rowData.lowerBoundCamber);
            set_dimension(Dimension::Camber, rowData.upperBoundCamber);

            // Stirrups
            for (const auto& zone : rowData.stirrupZones)
            {
                std::optional<Float64> spacing, length;
                if (0 <= rowData.stirrupResult)
                {
                    spacing = zone.spacing;
                    length = zone.length;
                }

                if (bSlab)
                {
                    SetColumnData(&ws, ++col, tableRow, rowData.stirrupResult < 0 ? _T("-") : WBFL::LRFD::RebarPool::GetBarSize(zone.barSize).c_str());
                }

                if (bUbeam)
                {
                    set_dimension(Dimension::StirrupZoneLength, length);
                    set_dimension(Dimension::StirrupSpacing, spacing);
                }
                else
                {
                    set_dimension(Dimension::StirrupSpacing, spacing);
                    set_dimension(Dimension::StirrupZoneLength, length);
                }
            }

            // Stirrup Height, H1 (Hg + "A" + 3")
            if (bIbeam || bUbeam)
            {
                set_dimension(Dimension::StirrupHeight, rowData.stirrupHeight[pgsTypes::metStart]);
                if (!bOneSlabOffset)
                {
                    set_dimension(Dimension::StirrupHeight, rowData.stirrupHeight[pgsTypes::metEnd]);
                }
            }

            //longitudinal rebar
            if (bSlab)
            {
                for (const auto& bars : { rowData.topBars, rowData.bottomBars })
                {
                    if (bars.empty())
                    {
                        SetColumnData(&ws, ++col, tableRow, _T("-"));
                        SetColumnData(&ws, ++col, tableRow, _T("-"));
                    }
                    else
                    {
                        // the schedule has room for one row of bars
                        SetColumnData(&ws, ++col, tableRow, WBFL::LRFD::RebarPool::GetBarSize(bars.back().barSize).c_str());
                        SetColumnData(&ws, ++col, tableRow, bars.back().nBars);
                    }
                }
            }

            // lifting and shipping, "-" if not analyzed
            set_dimension(Dimension::Camber, rowData.shippingDeflection);
            set_dimension(Dimension::LiftingLoopLocation, rowData.liftingLoopLocation);
            set_dimension(Dimension::ShippingSupport, rowData.leadingOverhang);
            set_dimension(Dimension::ShippingSupport, rowData.trailingOverhang);

            strValue = _T("-");
            if (rowData.rollStiffness.has_value())
            {
                spring.SetValue(rowData.rollStiffness.value());
                strValue.Format(_T("%0.0f"), spring.GetValue(true));

                // thousands separators
                const int start = (strValue[0] == _T('-')) ? 1 : 0;
                for (int i = strValue.GetLength() - 3; i > start; i -= 3)
                    strValue.Insert(i, _T(','));
            }
            SetColumnData(&ws, ++col, tableRow, strValue);

            set_dimension(Dimension::WheelSpacing, rowData.wheelSpacing);

            //set girder range
            CString strGirder;

            bool bSame = true;

            if (m_previous_row_data.size() != m_current_row_data.size())
                bSame = false;
            else
            {
                for (std::size_t i = 0; i < m_previous_row_data.size(); ++i)
                {
                    if (m_previous_row_data[i].CompareNoCase(m_current_row_data[i]) != 0)
                        bSame = false;
                }
            }

            m_previous_row_data = m_current_row_data;

            if (bSame)
            {
                strGirder.Format(_T("%s-%s"), GetColumnLabel(m_last_same_gdrID), GetColumnLabel(gdrIdx));
                SetColumnData(&ws, 1, firstSpanRow + m_last_same_gdrID, strGirder);

                CString strCell;

                strCell.Format(_T("C%d:%s%d"), firstSpanRow + m_last_same_gdrID + 1,
                    GetColumnLabel(m_current_row_data.size()), tableRow);
                Range cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
                cell.ClearContents();

                //merge and format cells
                for (IndexType i = 1; i <= m_previous_row_data.size() + 1; i++)
                {
                    CString strCol = GetColumnLabel(i);
                    CString strCell;
                    strCell.Format(_T("%s%d:%s%d"), strCol, firstSpanRow + m_last_same_gdrID + 1,
                        strCol, tableRow + 1);
                    Range cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
                    cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
                    cell.BorderAround(
                        COleVariant((long)1),
                        (long)3,
                        (long)-4105,
                        COleVariant((long)0)
                    );
                    strCell.Format(_T("%s%d:%s%d"), strCol, firstSpanRow + m_last_same_gdrID + 1,
                        strCol, tableRow);
                    cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
                    cell.SetRowHeight(COleVariant((long)0));
                }
            }
            else
            {
                m_last_same_gdrID = gdrIdx;
                SetColumnData(&ws, 1, tableRow, GetColumnLabel(gdrIdx));
            }
        }

        //set span
        SpanIndexType spanIdx = grpIdx;
        CString strSpan;
        strSpan.Format(_T("%s"), LABEL_SPAN(spanIdx));
        SetColumnData(&ws, 0, firstSpanRow, strSpan);

        //merge and format span cells
        CString strCell;
        strCell.Format(_T("A%d:A%d"), firstSpanRow + 1, firstSpanRow + nGirders);
        Range cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
        cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
        cell.BorderAround(
            COleVariant((long)1),
            (long)3,
            (long)-4105,
            COleVariant((long)0)
        );

        nPrevGirders += nGirders;
    }


    // the headings of the templates are for the camber at 40 and 120 days
    auto set_days = [&](ColumnIndexType col, LPCTSTR strBound, Float64 days, Float64 templateDays)
        {
            if (!IsEqual(days, templateDays))
            {
                CString strHeading;
                strHeading.Format(_T("%s BOUND @ %0.0f DAYS"), strBound, days);
                SetColumnData(&ws, col, firstTableRow - 1, strHeading);
            }
        };
    if (!m_schedule_data.empty())
    {
        set_days(lowerBoundCamberColumn, _T("LOWER"), m_schedule_data.front().minDays, CGirderScheduleData::BDM_MIN_DAYS);
        set_days(lowerBoundCamberColumn + 1, _T("UPPER"), m_schedule_data.front().maxDays, CGirderScheduleData::BDM_MAX_DAYS);

        const auto strCamberTiming = m_schedule_data.front().GetCamberTimingMessage();
        if (!strCamberTiming.empty())
        {
            m_warnings.emplace_back(CString(_T("-")) + strCamberTiming.c_str(), _T("Color"), (long)RGB(0, 0, 0));
        }
    }

    RowIndexType tableOffset = (bSlab ? 6 : 5);

    CString strCell;

    //set bottom of header to normal line weight
    strCell.Format(_T("A1:%s%d"), GetColumnLabel(m_previous_row_data.size() + 1), tableOffset - 1);
    Range cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
    Borders borders = cell.GetBorders();
    Border bottomBorder = borders.GetItem(9);
    bottomBorder.SetWeight(COleVariant((long)3));

    for (GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++)
    {
        tableOffset += pBridge->GetGirderCount(grpIdx);
    }


    //thicken table borders
    strCell.Format(_T("A1:%s%d"), GetColumnLabel(m_previous_row_data.size() + 1), tableOffset - 1);
    cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
    cell.BorderAround(
        COleVariant((long)1),
        (long)4,
        (long)-4105,
        COleVariant((long)0)
    );

    //thicken flange thickening table
    if (tf_rows > 0)
    {
        strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(0), 1, GetColumnLabel(11), 3 + tf_rows);
        cell = ws2.GetRange(COleVariant(strCell), COleVariant(strCell));
        cell.BorderAround(
            COleVariant((long)1),
            (long)4,
            (long)-4105,
            COleVariant((long)0)
        );
    }

    VARIANT var;
    VariantInit(&var);
    var.vt = VT_I4;
    var.lVal = RGB(0, 0, 0);
    m_warnings.emplace_back(_T("-End Types to be determined by the Designer."), _T("Color"), var);
    if (!bSlab)
    {
        if (bIbeam)
        {
            m_warnings.emplace_back(_T("-Intermediate Diaphragm Type to be determined by the Designer."), _T("Color"), var);
        }
        m_warnings.emplace_back(_T("-Ld to be determined by the Designer."), _T("Color"), var);
    }

    if (familyCLSID == CLSID_WFBeamFamily || familyCLSID == CLSID_UBeamFamily)
    {
        VARIANT var;
        VariantInit(&var);
        var.vt = VT_I4;
        var.lVal = RGB(0, 0, 0);
        m_warnings.emplace_back(
            _T("-H1 is computed as the height of the girder H + 3\" + \"A\" Dimension. Designers shall check H1 for the effect of vertical curve and increase as necessary."),
            _T("Color"), var);
    }


    //build strand extension table

    CString strValue;

    if (vStrandPatterns.size() != 0)
    {
        std::vector<ScheduleHeaderInfo> headerInfo;

        if (bUbeam)
        {
            headerInfo =
            {
                { 0, 6, tableOffset, 1, 0, _T("EXTENDED STRAND SCHEDULE") },
                { 0, 3, tableOffset + 1, 1, 0, _T("STRAND PATTERN") },
                { 3, 3, tableOffset + 1, 1, 0, _T("STRANDS TO EXTEND") }
            };
        }
        else
        {
            headerInfo =
            {
                { 0, 5, tableOffset, 1, 0, _T("EXTENDED STRAND SCHEDULE") },
                { 0, 3, tableOffset + 1, 1, 0, _T("STRAND PATTERN") },
                { 3, 2, tableOffset + 1, 1, 0, _T("STRANDS TO EXTEND") }
            };
        }

        for (const auto& info : headerInfo)
        {
            CString strCell;
            strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(info.colIdx), info.rowIdx + 1, GetColumnLabel(info.colIdx + info.colSpan - 1), info.rowIdx + info.rowSpan);
            Range cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
            cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
            cell.SetValue2(COleVariant(info.strValue));
            cell.BorderAround(
                COleVariant((long)1),
                (long)3,
                (long)-4105,
                COleVariant((long)0)
            );

            COleDispatchDriver font(cell.GetFont(), FALSE);

            font.SetProperty(0x60, VT_BOOL, TRUE);


            if (info.rowIdx == tableOffset)
            {
                font.SetProperty(0x68, VT_R8, 20.0);
            }
            else
            {
                font.SetProperty(0x68, VT_R8, 16.0);
            }
        }


        for (IndexType idx = 0; idx < vStrandPatterns.size(); idx++)
        {

            strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(0), tableOffset + 3 + idx, 
                GetColumnLabel(2), tableOffset + 3 + idx);
            Range cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
            cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
            cell.SetValue2(COleVariant(GetColumnLabel(idx)));
            cell.BorderAround(
                COleVariant((long)1),
                (long)3,
                (long)-4105,
                COleVariant((long)0)
            );

            strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(3), tableOffset + 3 + idx, 
                GetColumnLabel((bUbeam? 5 : 4)), tableOffset + 3 + idx);
            cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
            cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
            cell.SetValue2(COleVariant(vStrandPatterns[idx]));
            cell.BorderAround(
                COleVariant((long)1),
                (long)3,
                (long)-4105,
                COleVariant((long)0)
            );

        }

        //make outline bold
        strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(0), tableOffset + 1, GetColumnLabel((bUbeam ? 5 : 4)), 
            tableOffset + 2 + vStrandPatterns.size());
        cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
        cell.BorderAround(
            COleVariant((long)1),
            (long)4,
            (long)-4105,
            COleVariant((long)0)
        );
    }

    int nDebondHeadings = 0;

    if (vDebond.size() != 0)
    {

        nDebondHeadings = 2;

        strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(0), tableOffset + 3 + (vStrandPatterns.size() != 0 ? 1 : 0) + vStrandPatterns.size(),
            GetColumnLabel(4), tableOffset + 3 + (vStrandPatterns.size() != 0 ? 1 : 0) + vStrandPatterns.size());
        Range cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
        cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
        COleVariant vLeft((long)-4131, VT_I4);
        cell.SetHorizontalAlignment(vLeft);
        cell.SetValue2(COleVariant(_T("SCHEDULE LEGEND:")));
        COleDispatchDriver font(cell.GetFont(), FALSE);
        font.SetProperty(0x60, VT_BOOL, TRUE);
        font.SetProperty(0x68, VT_R8, 20.0);
        font.SetProperty(0x6A, VT_I4, (long)2);

        for (IndexType idx = 0; idx < vDebond.size(); idx++)
        {
            strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(0), tableOffset + 3 + nDebondHeadings + vStrandPatterns.size() + idx,
                GetColumnLabel(4), tableOffset + 3 + nDebondHeadings + vStrandPatterns.size() + idx);
            cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));

            CString strAsterisks;
            for (int i = 0; i < idx + 1; ++i)
            {
                strAsterisks += _T('*');
            }
            strValue.Format(_T("%s %d STRAND%s"), strAsterisks, vDebond[idx], (vDebond[idx] == 1? _T(" DEBONDED") :_T("S DEBONDED")));
            cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
            COleVariant vLeft((long)-4131, VT_I4);
            cell.SetHorizontalAlignment(vLeft);
            cell.SetValue2(COleVariant(strValue));
        }
    }

    if (m_debond_schedule.size() > 0)
    {
        std::vector<ScheduleHeaderInfo> headerInfo;

        headerInfo =
        {
            { 6, 9, tableOffset, 1, 0, _T("DEBONDED STRAND SCHEDULE") },
            { 6, 2, tableOffset + 1, 1, 0, _T("STRAND PATTERN") },
            { 8, 4, tableOffset + 1, 1, 0, _T("STRANDS TO DEBOND") },
            { 12, 3, tableOffset + 1, 1, 0, _T("DEBONDED LENGTH") }
        };

        for (const auto& info : headerInfo)
        {
            CString strCell;
            strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(info.colIdx), info.rowIdx + 1, GetColumnLabel(info.colIdx + info.colSpan - 1), info.rowIdx + info.rowSpan);
            Range cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
            cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
            cell.SetValue2(COleVariant(info.strValue));
            cell.BorderAround(
                COleVariant((long)1),
                (long)3,
                (long)-4105,
                COleVariant((long)0)
            );

            COleDispatchDriver font(cell.GetFont(), FALSE);

            font.SetProperty(0x60, VT_BOOL, TRUE);


            if (info.rowIdx == tableOffset)
            {
                font.SetProperty(0x68, VT_R8, 20.0);
            }
            else
            {
                font.SetProperty(0x68, VT_R8, 16.0);
            }
        }

        IndexType nCombos = 0;
        size_t prev_offset = 0;

        for (IndexType idx = 0; idx < m_debond_schedule.size(); idx++)
        {

            if (0 < m_debond_schedule[idx].size())
            {

                auto curr_offset = m_debond_schedule[idx].size() - 1;

                strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(6), tableOffset + 3 + prev_offset,
                    GetColumnLabel(7), tableOffset + 3 + prev_offset + curr_offset);
                Range cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
                cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
                cell.SetValue2(COleVariant(GetColumnLabel(idx)));
                cell.BorderAround(
                    COleVariant((long)1),
                    (long)3,
                    (long)-4105,
                    COleVariant((long)0)
                );

                prev_offset += m_debond_schedule[idx].size();

                for (const auto& map : m_debond_schedule[idx])
                {
                    strValue.Empty();

                    for (StrandIndexType strandIdx : map.second)
                    {
                        CString val;
                        val.Format(_T("%d, "), strandIdx + 1);
                        strValue.Append(val);
                    }

                    int pos = strValue.ReverseFind(_T(','));
                    if (pos != -1)
                    {
                        strValue.Delete(pos, 1);
                        strValue.TrimRight();
                    }

                    strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(8), tableOffset + 3 + nCombos,
                        GetColumnLabel(11), tableOffset + 3 + nCombos);
                    cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
                    cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));

                    cell.SetValue2(COleVariant(strValue));
                    cell.BorderAround(
                        COleVariant((long)1),
                        (long)3,
                        (long)-4105,
                        COleVariant((long)0)
                    );

                    strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(12), tableOffset + 3 + nCombos,
                        GetColumnLabel(14), tableOffset + 3 + nCombos);
                    cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
                    cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));


                    strValue = dimension_text(Dimension::DebondLength, map.first);
                    cell.SetValue2(COleVariant(strValue));
                    cell.BorderAround(
                        COleVariant((long)1),
                        (long)3,
                        (long)-4105,
                        COleVariant((long)0)
                    );

                    nCombos++;
                }
            }

        }

        //make outline bold
        strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(6), tableOffset + 1, GetColumnLabel(14),
            tableOffset + 2 + nCombos);
        cell = ws.GetRange(COleVariant(strCell), COleVariant(strCell));
        cell.BorderAround(
            COleVariant((long)1),
            (long)4,
            (long)-4105,
            COleVariant((long)0)
        );
        
    }


    AddDesignerNudges();

    if (m_warnings.size() != 0 || m_optimizations.size() != 0)
    {

        // Prepare VARIANTs
        VARIANT vtMissing, vtAfter;
        VariantInit(&vtMissing);
        vtMissing.vt = VT_ERROR;
        vtMissing.scode = DISP_E_PARAMNOTFOUND; // Excel "missing" parameter

        // Get last sheet so we can add after it
        long count = worksheets.GetCount();
        VARIANT vtIndex;
        vtIndex.vt = VT_I4;
        vtIndex.lVal = count;

        auto lastSheet = worksheets.GetItem(vtIndex);

        // Set vtAfter = lastSheet
        vtAfter.vt = VT_DISPATCH;
        vtAfter.pdispVal = lastSheet;

        // Add new worksheet AFTER last sheet
        IDispatch* newSheetDisp = worksheets.Add(vtMissing, vtAfter, vtMissing, vtMissing);

        // cast to Worksheet wrapper class
        _Worksheet newSheet = newSheetDisp;

        newSheet.SetName(_T("DESIGNER NOTES"));

        if (m_warnings.size() != 0)
        {
            strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(0), 1, GetColumnLabel(0), 1);
            Range cell = newSheet.GetRange(COleVariant(strCell), COleVariant(strCell));
            cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
            COleVariant vLeft((long)-4131, VT_I4);
            cell.SetHorizontalAlignment(vLeft);
            cell.SetValue2(COleVariant(_T("NOTES TO DESIGNER:")));

            for (IndexType idx = 0; idx < m_warnings.size(); idx++)
            {
                strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(0), 2 + idx, GetColumnLabel(30), 2 + idx);
                Range cell = newSheet.GetRange(COleVariant(strCell), COleVariant(strCell));

                COleDispatchDriver font(cell.GetFont(), FALSE);

                // Resolve property name -> DISPID
                LPOLESTR name = (LPOLESTR)(LPCTSTR)m_warnings[idx].prop;
                DISPID dispid = 0;
                HRESULT hr = font.m_lpDispatch->GetIDsOfNames(
                    IID_NULL, &name, 1, LOCALE_USER_DEFAULT, &dispid);

                if (SUCCEEDED(hr)) {
                    font.SetProperty(dispid, VT_VARIANT, &m_warnings[idx].var);
                }

                cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
                COleVariant vLeft((long)-4131, VT_I4);
                cell.SetHorizontalAlignment(vLeft);
                cell.SetValue2(COleVariant(m_warnings[idx].msg));
            }

        }

        if (m_optimizations.size() != 0)
        {
            strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(0), m_warnings.size() + 3, GetColumnLabel(0), m_warnings.size() + 3);
            Range cell = newSheet.GetRange(COleVariant(strCell), COleVariant(strCell));
            cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
            COleVariant vLeft((long)-4131, VT_I4);
            cell.SetHorizontalAlignment(vLeft);
            cell.SetValue2(COleVariant(_T("POSSIBLE FABRICATION OPTIMIZATIONS:")));

            for (IndexType idx = 0; idx < m_optimizations.size(); idx++)
            {
                strCell.Format(_T("%s%d:%s%d"), GetColumnLabel(0), m_warnings.size() + 4 + idx, GetColumnLabel(30), m_warnings.size() + 4 + idx);
                Range cell = newSheet.GetRange(COleVariant(strCell), COleVariant(strCell));

                COleDispatchDriver font(cell.GetFont(), FALSE);

                // Resolve property name -> DISPID
                LPOLESTR name = (LPOLESTR)(LPCTSTR)m_optimizations[idx].prop;
                DISPID dispid = 0;
                HRESULT hr = font.m_lpDispatch->GetIDsOfNames(
                    IID_NULL, &name, 1, LOCALE_USER_DEFAULT, &dispid);

                if (SUCCEEDED(hr)) {
                    font.SetProperty(dispid, VT_VARIANT, &m_optimizations[idx].var);
                }

                cell.Merge(COleVariant((short)VARIANT_FALSE, VT_BOOL));
                COleVariant vLeft((long)-4131, VT_I4);
                cell.SetHorizontalAlignment(vLeft);
                cell.SetValue2(COleVariant(m_optimizations[idx].msg));
            }
            
        }

        m_warnings.clear();
        m_optimizations.clear();
    }





    AFX_MANAGE_STATE(AfxGetStaticModuleState());

    // Deal with file create name
    CString default_name(_T("Girder_Schedule"));
    TCHAR strFilter[] = _T("Excel Worksheet (*.xlsx)|*.xlsx|") _T("Comma Separated Value text File (*.csv)|*.csv|");
    TCHAR strSuffix[] = _T("xlsx") _T("csv");
    enum enSuffixIdx { esiExcel = 1, esiCSV } suffIdx(esiExcel);

    // Create file dialog
    CString file_path;
    CFileDialog  fildlg(FALSE, strSuffix, default_name, OFN_HIDEREADONLY, strFilter);
    if (fildlg.DoModal() == IDOK)
    {
        // Get full pathname of selected file 
        file_path = fildlg.GetPathName();
        suffIdx = (enSuffixIdx)fildlg.m_ofn.nFilterIndex; // file type selected in dialog

        // See if the file currently exists 
        if (DoesFileExist(file_path))
        {
            // See if the user wants to overwrite file 
            CString msg(_T(" The file: "));
            msg += file_path + _T(" exists. Overwrite it?");
            int stm = AfxMessageBox(msg, MB_YESNOCANCEL | MB_ICONQUESTION);
            if (stm != IDYES)
            {
                return;
            }
            else
            {
                if (0 == ::DeleteFile(file_path))
                {
                    CString errMsg = CString(_T("Error deleting the file: \" ")) + file_path + CString(_T(" \". Could it be open in another program (e.g., Excel)? Export cannot continue."));
                    PGS_THROW_UNWIND(ExportFailed, errMsg.GetString());
                }
            }
        }
    }
    else
    {
        return;
    }


    // Save file
    while (!CommitExcel(excel, worksheets, file_path))
    {
        CString strMsg;
        CFileStatus status;
        CFile::GetStatus(file_path, status);
        if (status.m_attribute & CFile::readOnly)
        {
            strMsg.Format(_T("Cannot save the file %s\r\nThe file exists and is marked Read-Only.\r\nClick Ok to enter another file name, or Cancel."), file_path);
        }
        else
        {
            strMsg.Format(_T("Unable to save %s because it is already open. \r\nClick Ok to enter another file name, or Cancel."), file_path);
        }

        int st = AfxMessageBox(strMsg, MB_OKCANCEL);

        if (st == IDOK)
        {

            // user wants to rename the file
            CString strExcelFilter(_T("Microsoft Excel Files (*.xlsx)"));
            CString strFileExtension(_T("xlsx"));

            CFileDialog fileDlg2(FALSE, strFileExtension, file_path, OFN_HIDEREADONLY, strExcelFilter);
            if (fileDlg2.DoModal() != IDOK) st = IDCANCEL;
            file_path = fileDlg2.GetPathName();
        }

        if (st != IDOK)
        {
            // Without this, Cancel tried the same file again, and there was no way out
            return; // Excel, which nobody has seen, closes when the last reference to it goes away
        }
    }
}

