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
#include <System/InputRules.h>
#include <PsgLib\DeckRebarData.h>
#include <LRFD\RebarPool.h>


CDeckRebarData::CDeckRebarData()
{
   TopCover    = WBFL::Units::ConvertToSysUnits(2.0,WBFL::Units::Measure::Inch);
   BottomCover = WBFL::Units::ConvertToSysUnits(2.0,WBFL::Units::Measure::Inch);

   TopRebarType = WBFL::Materials::Rebar::Type::A615;
   TopRebarGrade = WBFL::Materials::Rebar::Grade::Grade60;
   TopRebarSize = WBFL::Materials::Rebar::Size::bsNone;

   BottomRebarType = WBFL::Materials::Rebar::Type::A615;
   BottomRebarGrade = WBFL::Materials::Rebar::Grade::Grade60;
   BottomRebarSize = WBFL::Materials::Rebar::Size::bsNone;

   TopSpacing    = WBFL::Units::ConvertToSysUnits(18.0,WBFL::Units::Measure::Inch);
   BottomSpacing = WBFL::Units::ConvertToSysUnits(18.0,WBFL::Units::Measure::Inch);

   // default values are for LRFD empirical deck design
   TopLumpSum    = WBFL::Units::ConvertToSysUnits(0.18,WBFL::Units::Measure::Inch2PerFoot);
   BottomLumpSum = WBFL::Units::ConvertToSysUnits(0.27,WBFL::Units::Measure::Inch2PerFoot);
}

std::vector<CDeckRebarData::NegMomentRebarData> CDeckRebarData::GetSupplementalReinforcement(PierIndexType pierIdx) const
{
   std::vector<CDeckRebarData::NegMomentRebarData> vSupplementalRebarData;
   for (const auto& nmRebar : NegMomentRebar)
   {
      if ( nmRebar.PierIdx == pierIdx )
      {
         vSupplementalRebarData.push_back(nmRebar);
      }
   }

   return vSupplementalRebarData;
}

void CDeckRebarData::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("DeckRebar"),3.0);

   pStrSave->Property(_T("TopCover"), TopCover);
   pStrSave->Property(_T("TopLumpSumArea"), TopLumpSum);
   pStrSave->Property(_T("TopRebarType"), +TopRebarType);
   pStrSave->Property(_T("TopRebarGrade"), +TopRebarGrade);
   pStrSave->Property(_T("TopRebarSize"), +TopRebarSize);
   pStrSave->Property(_T("TopSpacing"), TopSpacing);

   pStrSave->Property(_T("BottomCover"), BottomCover);
   pStrSave->Property(_T("BottomLumpSumArea"), BottomLumpSum);
   pStrSave->Property(_T("BottomRebarType"), +BottomRebarType);
   pStrSave->Property(_T("BottomRebarGrade"), +BottomRebarGrade);
   pStrSave->Property(_T("BottomRebarSize"), +BottomRebarSize);
   pStrSave->Property(_T("BottomSpacing"), BottomSpacing);

   pStrSave->Property(_T("NegMomentCount"), (long)NegMomentRebar.size());
   std::vector<NegMomentRebarData>::iterator iter;
   for ( iter = NegMomentRebar.begin(); iter != NegMomentRebar.end(); iter++ )
   {
      NegMomentRebarData& rebar = *iter;
      pStrSave->BeginUnit(_T("NegMomentRebar"),1.0);

      pStrSave->Property(_T("Pier"), rebar.PierIdx);
      pStrSave->Property(_T("Mat"), rebar.Mat);
      pStrSave->Property(_T("LumpSumArea"), rebar.LumpSum);
      pStrSave->Property(_T("RebarType"), +rebar.RebarType);
      pStrSave->Property(_T("RebarGrade"), +rebar.RebarGrade);
      pStrSave->Property(_T("RebarSize"), +rebar.RebarSize);
      pStrSave->Property(_T("Spacing"), rebar.Spacing);
      pStrSave->Property(_T("LeftCutoff"), rebar.LeftCutoff);
      pStrSave->Property(_T("RightCutoff"), rebar.RightCutoff);

      pStrSave->EndUnit();
   }

   pStrSave->EndUnit();
}

void CDeckRebarData::Validate(WBFL::System::ValidationReport& report) const
{
   using namespace WBFL::System;

   auto checkMat = [&report](auto size, Float64 spacing, Float64 lumpSum, const ContextFields& context)
   {
      // without bars the spacing isn't used
      if (size != WBFL::Materials::Rebar::Size::bsNone) RequirePositive(report, spacing, _T("PGS.DeckRebar.Spacing"), _T("The spacing of the deck reinforcement"), context);
      RequireZeroOrMore(report, lumpSum, _T("PGS.DeckRebar.LumpSum"), _T("The lump sum area of the deck reinforcement"), context);
   };

   checkMat(TopRebarSize, TopSpacing, TopLumpSum, { {_T("mat"), _T("top")} });
   checkMat(BottomRebarSize, BottomSpacing, BottomLumpSum, { {_T("mat"), _T("bottom")} });
   for (size_t i = 0; i < NegMomentRebar.size(); i++)
   {
      const auto& bars = NegMomentRebar[i];
      const ContextFields context{ {_T("row"), i} };
      checkMat(bars.RebarSize, bars.Spacing, bars.LumpSum, context);
      RequireZeroOrMore(report, bars.LeftCutoff, _T("PGS.DeckRebar.Cutoff"), _T("The distance from the pier to the end of a deck bar"), context);
      RequireZeroOrMore(report, bars.RightCutoff, _T("PGS.DeckRebar.Cutoff"), _T("The distance from the pier to the end of a deck bar"), context);
   }
}

void CDeckRebarData::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrLoad->BeginUnit(_T("DeckRebar"));


   Float64 version = pStrLoad->GetVersion();

   if ( 2.0 == version )
   {
      std::_tstring strRebarMaterial = WBFL::System::Read<std::_tstring>(pStrLoad, _T("RebarType"));
   }

   TopCover = WBFL::System::Read<Float64>(pStrLoad, _T("TopCover"));

   TopLumpSum = WBFL::System::Read<Float64>(pStrLoad, _T("TopLumpSumArea"));

   if ( version < 3 )
   {
      auto bar = WBFL::LRFD::RebarPool::ReadOldRebar(pStrLoad, _T("TopRebarKey"));
      TopRebarGrade = bar.Grade;
      TopRebarType = bar.Type;
      TopRebarSize = bar.Size;
   }
   else
   {
      TopRebarType = WBFL::Materials::Rebar::Type(WBFL::System::Read<Int32>(pStrLoad, _T("TopRebarType")));

      TopRebarGrade = WBFL::Materials::Rebar::Grade(WBFL::System::Read<Int32>(pStrLoad, _T("TopRebarGrade")));

      TopRebarSize = WBFL::Materials::Rebar::Size(WBFL::System::Read<Int32>(pStrLoad, _T("TopRebarSize")));
   }

   TopSpacing = WBFL::System::Read<Float64>(pStrLoad, _T("TopSpacing"));

   BottomCover = WBFL::System::Read<Float64>(pStrLoad, _T("BottomCover"));

   BottomLumpSum = WBFL::System::Read<Float64>(pStrLoad, _T("BottomLumpSumArea"));


   if ( version < 3 )
   {
      auto bar = WBFL::LRFD::RebarPool::ReadOldRebar(pStrLoad, _T("BottomRebarKey"));
      BottomRebarGrade = bar.Grade;
      BottomRebarType = bar.Type;
      BottomRebarSize = bar.Size;
   }
   else
   {
      BottomRebarType = WBFL::Materials::Rebar::Type(WBFL::System::Read<Int32>(pStrLoad, _T("BottomRebarType")));

      BottomRebarGrade = WBFL::Materials::Rebar::Grade(WBFL::System::Read<Int32>(pStrLoad, _T("BottomRebarGrade")));

      BottomRebarSize = WBFL::Materials::Rebar::Size(WBFL::System::Read<Int32>(pStrLoad, _T("BottomRebarSize")));
   }

   BottomSpacing = WBFL::System::Read<Float64>(pStrLoad, _T("BottomSpacing"));

   IndexType count = WBFL::System::ReadCount(pStrLoad, _T("NegMomentCount"), WBFL::System::MaxCount);
   NegMomentRebar.clear();

   for ( IndexType i = 0; i < count; i++ )
   {
      NegMomentRebarData rebar;
      pStrLoad->BeginUnit(_T("NegMomentRebar"));

      rebar.PierIdx = WBFL::System::Read<Int16>(pStrLoad, _T("Pier"));

      rebar.Mat = (RebarMat)WBFL::System::Read<Int16>(pStrLoad, _T("Mat"));

      rebar.LumpSum = WBFL::System::Read<Float64>(pStrLoad, _T("LumpSumArea"));

      if ( version < 3 )
      {
         auto bar = WBFL::LRFD::RebarPool::ReadOldRebar(pStrLoad, _T("RebarKey"));
         rebar.RebarGrade = bar.Grade;
         rebar.RebarType = bar.Type;
         rebar.RebarSize = bar.Size;
      }
      else
      {
         rebar.RebarType = WBFL::Materials::Rebar::Type(WBFL::System::Read<Int32>(pStrLoad, _T("RebarType")));

         rebar.RebarGrade = WBFL::Materials::Rebar::Grade(WBFL::System::Read<Int32>(pStrLoad, _T("RebarGrade")));

         rebar.RebarSize = WBFL::Materials::Rebar::Size(WBFL::System::Read<Int32>(pStrLoad, _T("RebarSize")));
      }

      rebar.Spacing = WBFL::System::Read<Float64>(pStrLoad, _T("Spacing"));

      rebar.LeftCutoff = WBFL::System::Read<Float64>(pStrLoad, _T("LeftCutoff"));

      rebar.RightCutoff = WBFL::System::Read<Float64>(pStrLoad, _T("RightCutoff"));

      pStrLoad->EndUnit();

      NegMomentRebar.push_back(rebar);
   }

   pStrLoad->EndUnit();
}

bool CDeckRebarData::operator!=(const CDeckRebarData& rOther) const
{
   return !operator==(rOther);
}

bool CDeckRebarData::operator==(const CDeckRebarData& rOther) const
{
   if ( TopCover != rOther.TopCover )
   {
      return false;
   }

   if ( BottomCover != rOther.BottomCover )
   {
      return false;
   }

   if ( TopRebarType != rOther.TopRebarType )
   {
      return false;
   }

   if ( TopRebarGrade != rOther.TopRebarGrade )
   {
      return false;
   }

   if ( TopRebarSize != rOther.TopRebarSize )
   {
      return false;
   }


   if ( BottomRebarType != rOther.BottomRebarType )
   {
      return false;
   }

   if ( BottomRebarGrade != rOther.BottomRebarGrade )
   {
      return false;
   }

   if ( BottomRebarSize != rOther.BottomRebarSize )
   {
      return false;
   }
 
   if ( TopSpacing != rOther.TopSpacing )
   {
      return false;
   }

   if ( BottomSpacing != rOther.BottomSpacing )
   {
      return false;
   }

   if ( TopLumpSum != rOther.TopLumpSum )
   {
      return false;
   }

   if ( BottomLumpSum != rOther.BottomLumpSum )
   {
      return false;
   }

   if ( NegMomentRebar != rOther.NegMomentRebar )
   {
      return false;
   }

   return true;
}

bool CDeckRebarData::NegMomentRebarData::operator!=(const CDeckRebarData::NegMomentRebarData& rOther) const
{
   return !operator==(rOther);
}

bool CDeckRebarData::NegMomentRebarData::operator==(const CDeckRebarData::NegMomentRebarData& rOther) const
{
   if ( PierIdx != rOther.PierIdx )
   {
      return false;
   }

   if ( Mat != rOther.Mat )
   {
      return false;
   }

   if ( LumpSum != rOther.LumpSum )
   {
      return false;
   }

   if ( RebarType != rOther.RebarType )
   {
      return false;
   }

   if ( RebarGrade != rOther.RebarGrade )
   {
      return false;
   }

   if ( RebarSize != rOther.RebarSize )
   {
      return false;
   }

   if ( Spacing != rOther.Spacing )
   {
      return false;
   }

   if ( LeftCutoff != rOther.LeftCutoff )
   {
      return false;
   }

   if ( RightCutoff != rOther.RightCutoff )
   {
      return false;
   }

   return true;
}
