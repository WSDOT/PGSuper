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
#include <System/CheckedRead.h>
#include <PsgLib\LongitudinalRebarData.h>
#include <LRFD\RebarPool.h>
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

void CLongitudinalRebarData::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrLoad->BeginUnit(_T("LongitudinalRebar")); 
   Float64 version = pStrLoad->GetVersion();


   if ( 2.0 == version )
   {
      std::_tstring strRebarMaterial = WBFL::System::Read<std::_tstring>(pStrLoad, _T("RebarType"));
   }

   if ( 2 < version )
   {

      BarGrade = WBFL::Materials::Rebar::Grade(WBFL::System::Read<Int32>(pStrLoad, _T("BarGrade")));

      BarType = WBFL::Materials::Rebar::Type(WBFL::System::Read<Int32>(pStrLoad, _T("BarType")));
   }


   IndexType count = WBFL::System::ReadCount(pStrLoad, _T("RebarRowCount"), WBFL::System::MaxCount);

   RebarRows.clear();
   for ( IndexType row = 0; row < count; row++ )
   {
      pStrLoad->BeginUnit(_T("RebarRow"));

      Float64 bar_version = pStrLoad->GetVersion();

      RebarRow rebar_row;

      if ( 2 < bar_version )
      {
         rebar_row.BarLayout = (pgsTypes::RebarLayoutType)(WBFL::System::Read<Int32>(pStrLoad, _T("BarLayout")));

         rebar_row.DistFromEnd = WBFL::System::Read<Float64>(pStrLoad, _T("DistFromEnd"));

         rebar_row.BarLength = WBFL::System::Read<Float64>(pStrLoad, _T("BarLength"));
      }

      rebar_row.Face = (pgsTypes::FaceType)(WBFL::System::Read<Int32>(pStrLoad, _T("Face")));

      rebar_row.Cover = WBFL::System::Read<Float64>(pStrLoad, _T("Cover"));

      rebar_row.NumberOfBars = static_cast<Int32>(WBFL::System::ReadCount(pStrLoad, _T("NumberOfBars"), WBFL::System::MaxCount));

      if ( bar_version < 2 )
      {
         rebar_row.BarSize = WBFL::LRFD::RebarPool::ReadOldRebar(pStrLoad, _T("BarSize")).Size;
      }
      else
      {
         rebar_row.BarSize = WBFL::Materials::Rebar::Size(WBFL::System::Read<Int32>(pStrLoad, _T("BarSize")));
      }

      rebar_row.BarSpacing = WBFL::System::Read<Float64>(pStrLoad, _T("BarSpacing"));

      if (3 < bar_version)
      {
         // added in version 4
         rebar_row.bExtendedLeft = WBFL::System::Read<bool>(pStrLoad, _T("ExtendedLeft"));

         rebar_row.bExtendedRight = WBFL::System::Read<bool>(pStrLoad, _T("ExtendedRight"));
      }

      RebarRows.push_back(rebar_row);

      pStrLoad->EndUnit();
   }

   pStrLoad->EndUnit();
}

void CLongitudinalRebarData::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("LongitudinalRebar"),4.0);

   pStrSave->Property(_T("BarGrade"), +BarGrade);
   pStrSave->Property(_T("BarType"), +BarType);

   IndexType count = RebarRows.size();
   pStrSave->Property(_T("RebarRowCount"), count);
   std::vector<RebarRow>::iterator iter;
   for ( iter = RebarRows.begin(); iter != RebarRows.end(); iter++ )
   {
      pStrSave->BeginUnit(_T("RebarRow"),4.0);
      const RebarRow& rebar_row = *iter;

      pStrSave->Property(_T("BarLayout"), rebar_row.BarLayout);
      pStrSave->Property(_T("DistFromEnd"), rebar_row.DistFromEnd);
      pStrSave->Property(_T("BarLength"), rebar_row.BarLength);

      pStrSave->Property(_T("Face"), rebar_row.Face);
      pStrSave->Property(_T("Cover"), rebar_row.Cover);
      pStrSave->Property(_T("NumberOfBars"), rebar_row.NumberOfBars);
      pStrSave->Property(_T("BarSize"), +rebar_row.BarSize);
      pStrSave->Property(_T("BarSpacing"), rebar_row.BarSpacing);

      // added in version 4
      pStrSave->Property(_T("ExtendedLeft"), rebar_row.bExtendedLeft);
      pStrSave->Property(_T("ExtendedRight"), rebar_row.bExtendedRight);
      pStrSave->EndUnit();
   }


   pStrSave->EndUnit();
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
