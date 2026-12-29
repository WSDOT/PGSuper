///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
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

#include "StdAfx.h"
#include <WBFLTools/StructuredStorageShim.h>
#include <PsgLib\LongitudinalRebarData.h>
#include <LRFD\RebarPool.h>
#include <WBFLTools\StructuredStorageComAdapter.h>
#include <PsgLib\GirderLibraryEntry.h>
#include <Units\Convert.h>
#include <System/InputRules.h>
#include <StdIo.h>
#include <StrData.cpp>
#include <atlbase.h>
#include <algorithm>


/****************************************************************************
CLASS
   CLongitudinalRebarData
****************************************************************************/



////////////////////////// PUBLIC     ///////////////////////////////////////

//======================== LIFECYCLE  =======================================
CLongitudinalRebarData::CLongitudinalRebarData() :
BarType(WBFL::Materials::Rebar::Type::A615),
BarGrade(WBFL::Materials::Rebar::Grade::Grade60)
{
}

CLongitudinalRebarData::~CLongitudinalRebarData()
{
}

bool CLongitudinalRebarData::operator == (const CLongitudinalRebarData& rOther) const
{
   if ( BarType != rOther.BarType )
   {
      return false;
   }

   if ( BarGrade != rOther.BarGrade )
   {
      return false;
   }

   return (RebarRows == rOther.RebarRows);
}

bool CLongitudinalRebarData::operator != (const CLongitudinalRebarData& rOther) const
{
   return !operator==( rOther );
}

HRESULT CLongitudinalRebarData::Load(IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   USES_CONVERSION;

   HRESULT hr = S_OK;

   pStrLoad->BeginUnit(_T("LongitudinalRebar")); 
   Float64 version;
   pStrLoad->get_Version(&version);

   CComVariant var;

   if ( 2.0 == version )
   {
      var.Clear();
      var.vt = VT_BSTR;
      WBFL::Tools::ReadRequired(pStrLoad, _T("RebarType"),&var);
      std::_tstring strRebarMaterial = OLE2T(var.bstrVal);
   }

   if ( 2 < version )
   {
      var.vt = VT_I4;

      WBFL::Tools::ReadRequired(pStrLoad, _T("BarGrade"), &var);
      BarGrade = WBFL::Materials::Rebar::Grade(var.lVal);

      WBFL::Tools::ReadRequired(pStrLoad, _T("BarType"), &var);
      BarType = WBFL::Materials::Rebar::Type(var.lVal);
   }


   var.Clear();
   var.vt = VT_INDEX;
   WBFL::Tools::ReadRequiredCount(pStrLoad, _T("RebarRowCount"), &var);
   IndexType count = VARIANT2INDEX(var);

   RebarRows.clear();
   for ( IndexType row = 0; row < count; row++ )
   {
      pStrLoad->BeginUnit(_T("RebarRow"));

      Float64 bar_version;
      pStrLoad->get_Version(&bar_version);

      RebarRow rebar_row;

      if ( 2 < bar_version )
      {
         var.vt = VT_I4;
         WBFL::Tools::ReadRequired(pStrLoad, _T("BarLayout"),         &var);
         rebar_row.BarLayout = (pgsTypes::RebarLayoutType)(var.lVal);

         var.vt = VT_R8;
         WBFL::Tools::ReadRequired(pStrLoad, _T("DistFromEnd"),        &var);
         rebar_row.DistFromEnd = var.dblVal;

         var.vt = VT_R8;
         WBFL::Tools::ReadRequired(pStrLoad, _T("BarLength"),        &var);
         rebar_row.BarLength = var.dblVal;
      }

      var.vt = VT_I4;
      WBFL::Tools::ReadRequired(pStrLoad, _T("Face"),         &var);
      rebar_row.Face = (pgsTypes::FaceType)(var.lVal);

      var.vt = VT_R8;
      WBFL::Tools::ReadRequired(pStrLoad, _T("Cover"),        &var);
      rebar_row.Cover = var.dblVal;

      var.vt = VT_I4;
      WBFL::Tools::ReadRequiredCount(pStrLoad, _T("NumberOfBars"), &var);
      rebar_row.NumberOfBars = var.lVal;

      if ( bar_version < 2 )
      {
         CStructuredLoad load(pStrLoad);
         rebar_row.BarSize = WBFL::LRFD::RebarPool::ReadOldRebar(&load, _T("BarSize")).Size;
      }
      else
      {
         var.vt = VT_I4;
         WBFL::Tools::ReadRequired(pStrLoad, _T("BarSize"), &var);
         rebar_row.BarSize = WBFL::Materials::Rebar::Size(var.lVal);
      }

      var.vt = VT_R8;
      WBFL::Tools::ReadRequired(pStrLoad, _T("BarSpacing"), &var);
      rebar_row.BarSpacing = var.dblVal;

      if (3 < bar_version)
      {
         // added in version 4
         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pStrLoad, _T("ExtendedLeft"), &var);
         rebar_row.bExtendedLeft = (var.boolVal == VARIANT_TRUE);

         WBFL::Tools::ReadRequired(pStrLoad, _T("ExtendedRight"), &var);
         rebar_row.bExtendedRight = (var.boolVal == VARIANT_TRUE);
      }

      RebarRows.push_back(rebar_row);

      pStrLoad->EndUnit();
   }

   pStrLoad->EndUnit();

   return hr;
}

HRESULT CLongitudinalRebarData::Save(IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   HRESULT hr = S_OK;


   pStrSave->BeginUnit(_T("LongitudinalRebar"),4.0);

   pStrSave->put_Property(_T("BarGrade"),     CComVariant(+BarGrade));
   pStrSave->put_Property(_T("BarType"),      CComVariant(+BarType));

   IndexType count = RebarRows.size();
   pStrSave->put_Property(_T("RebarRowCount"),CComVariant(count));
   std::vector<RebarRow>::iterator iter;
   for ( iter = RebarRows.begin(); iter != RebarRows.end(); iter++ )
   {
      pStrSave->BeginUnit(_T("RebarRow"),4.0);
      const RebarRow& rebar_row = *iter;

      pStrSave->put_Property(_T("BarLayout"),     CComVariant(rebar_row.BarLayout));
      pStrSave->put_Property(_T("DistFromEnd"),   CComVariant(rebar_row.DistFromEnd));
      pStrSave->put_Property(_T("BarLength"),     CComVariant(rebar_row.BarLength));

      pStrSave->put_Property(_T("Face"),         CComVariant(rebar_row.Face));
      pStrSave->put_Property(_T("Cover"),        CComVariant(rebar_row.Cover));
      pStrSave->put_Property(_T("NumberOfBars"), CComVariant(rebar_row.NumberOfBars));
      pStrSave->put_Property(_T("BarSize"),      CComVariant(+rebar_row.BarSize));
      pStrSave->put_Property(_T("BarSpacing"),   CComVariant(rebar_row.BarSpacing));

      // added in version 4
      pStrSave->put_Property(_T("ExtendedLeft"), CComVariant(rebar_row.bExtendedLeft));
      pStrSave->put_Property(_T("ExtendedRight"), CComVariant(rebar_row.bExtendedRight));
      pStrSave->EndUnit();
   }


   pStrSave->EndUnit();

   return hr;
}

void CLongitudinalRebarData::CopyGirderEntryData(const GirderLibraryEntry* pGirderEntry)
{
   GirderLibraryEntry::LongSteelInfoVec lsiv = pGirderEntry->GetLongSteelInfo();
   GirderLibraryEntry::LongSteelInfoVec::iterator iter;

   pGirderEntry->GetLongSteelMaterial(BarType,BarGrade);

   RebarRows.clear();
   for ( iter = lsiv.begin(); iter != lsiv.end(); iter++ )
   {
      GirderLibraryEntry::LongSteelInfo& lsi = *iter;

      RebarRow rebar_row;
      rebar_row.BarLayout    = lsi.BarLayout;
      rebar_row.BarLength    = lsi.BarLength;
      rebar_row.DistFromEnd  = lsi.DistFromEnd;

      rebar_row.Face         = lsi.Face;
      rebar_row.NumberOfBars = lsi.NumberOfBars;
      rebar_row.Cover      = lsi.Cover;
      rebar_row.BarSize    = lsi.BarSize;
      rebar_row.BarSpacing = lsi.BarSpacing;

      RebarRows.push_back(rebar_row);
   }

   //strRebarMaterial = rGird.GetLongSteelMaterial();
}

bool CLongitudinalRebarData::RebarRow::operator==(const RebarRow& other) const
{
   if (BarLayout != other.BarLayout)
   {
      return false;
   }

   if (BarLayout != pgsTypes::blFullLength)
   {
      if (BarLayout != pgsTypes::blMidGirderEnds)
      {
         if (!IsEqual(BarLength, other.BarLength)) return false;
      }

      if (BarLayout != pgsTypes::blMidGirderLength)
      {
         if (!IsEqual(DistFromEnd, other.DistFromEnd)) return false;
      }
   }

   if (Face != other.Face) return false;
   if (BarSize != other.BarSize) return false;
   if (!IsEqual(Cover, other.Cover)) return false;
   if (!IsEqual(BarSpacing, other.BarSpacing)) return false;
   if (NumberOfBars != other.NumberOfBars) return false;

   if (
      BarLayout == pgsTypes::blFullLength ||
      ((BarLayout == pgsTypes::blFromLeft || BarLayout == pgsTypes::blFromRight) && IsZero(DistFromEnd))
      )
   {
      if (bExtendedLeft != other.bExtendedLeft || bExtendedRight != other.bExtendedRight)
      {
         return false;
      }
   }

   return true;
};

bool CLongitudinalRebarData::RebarRow::IsLeftEndExtended() const
{
   if (bExtendedLeft)
   {
      if (
         BarLayout == pgsTypes::blFullLength ||
         (BarLayout == pgsTypes::blFromLeft && IsZero(DistFromEnd))
         )
      {
         return true;
      }
   }

   return false;
}

bool CLongitudinalRebarData::RebarRow::IsRightEndExtended() const
{
   if (bExtendedRight)
   {
      if (
         BarLayout == pgsTypes::blFullLength ||
         (BarLayout == pgsTypes::blFromRight && IsZero(DistFromEnd))
         )
      {
         return true;
      }
   }

   return false;
}

void CLongitudinalRebarData::Validate(WBFL::System::ValidationReport& report) const
{
   using namespace WBFL::System;

   for (size_t i = 0; i < RebarRows.size(); i++)
   {
      const auto& row = RebarRows[i];
      if (row.BarSize == WBFL::Materials::Rebar::Size::bsNone) continue;

      const ContextFields context{ {_T("row"), i + 1} };
      const std::_tstring inRow = _T(" in row ") + std::to_wstring(i + 1) + _T(" of the longitudinal reinforcement");

      if (row.NumberOfBars == INVALID_INDEX)
      {
         report.AddError(_T("PGS.LongitudinalRebar.Count"), _T("There isn't a number of bars") + inRow + _T("."), context);
      }
      RequireZeroOrMore(report, row.Cover, _T("PGS.LongitudinalRebar.Cover"), _T("The cover") + inRow, context);
      RequireZeroOrMore(report, row.BarSpacing, _T("PGS.LongitudinalRebar.Spacing"), _T("The bar spacing") + inRow, context);

      // Which dimensions are used depends on the layout, as in RebarRow::GetRebarStartEnd
      const bool isFromEnd = row.BarLayout == pgsTypes::blFromLeft || row.BarLayout == pgsTypes::blFromRight;
      if (isFromEnd || row.BarLayout == pgsTypes::blMidGirderLength)
      {
         RequirePositive(report, row.BarLength, _T("PGS.LongitudinalRebar.Length"), _T("The bar length") + inRow, context);
      }
      if (isFromEnd || row.BarLayout == pgsTypes::blMidGirderEnds)
      {
         RequireZeroOrMore(report, row.DistFromEnd, _T("PGS.LongitudinalRebar.DistanceFromEnd"), _T("The distance from the end of the girder") + inRow, context);
      }
   }
}

bool CLongitudinalRebarData::RebarRow::GetRebarStartEnd(Float64 segmentLength, Float64* pBarStart, Float64* pBarEnd) const
{

   *pBarStart = 0.0;
   *pBarEnd   = 0.0;

   if ( WBFL::Materials::Rebar::Size::bsNone != BarSize && 0 < NumberOfBars )
   {
      // Determine longitudinal start and end of rebar layout
      if(BarLayout == pgsTypes::blFullLength)
      {
         *pBarStart = 0.0;
         *pBarEnd = segmentLength;
      }
      else if(BarLayout == pgsTypes::blFromLeft)
      {
         if (DistFromEnd < segmentLength)
         {
            *pBarStart = DistFromEnd;
            if (*pBarStart + BarLength < segmentLength)
            {
               *pBarEnd = *pBarStart + BarLength;
            }
            else
            {
               *pBarEnd = segmentLength;
            }
         }
         else
         {
            return false; // no bar within girder
         }
      }
      else if(BarLayout == pgsTypes::blFromRight)
      {
         if (DistFromEnd < segmentLength)
         {
            *pBarEnd = segmentLength - DistFromEnd;
            if (*pBarEnd - BarLength > 0.0)
            {
               *pBarStart = *pBarEnd - BarLength;
            }
            else
            {
               *pBarStart = 0.0;
            }
         }
         else
         {
            return false; // no bar within girder
         }
      }
      else if(BarLayout == pgsTypes::blMidGirderEnds)
      {
         Float64 gl2 = segmentLength/2.0;

         if (DistFromEnd < gl2)
         {
            *pBarStart = DistFromEnd;
            *pBarEnd   = segmentLength - DistFromEnd;
         }
         else
         {
            return false; // no bar within girder
         }
      }
      else if(BarLayout == pgsTypes::blMidGirderLength)
      {
         Float64 gl2 = segmentLength/2.0;

         if (segmentLength < BarLength)
         {
            *pBarStart = 0.0;
            *pBarEnd   = segmentLength;
         }
         else
         {
            *pBarStart = gl2 - BarLength/2.0;
            *pBarEnd   = gl2 + BarLength/2.0;
         }
      }
      else
      {
         ATLASSERT(false); // new bar layout type?
      }

      ATLASSERT(*pBarStart < *pBarEnd);

      return true;
   }
   else
   {
      return false;
   }
}
