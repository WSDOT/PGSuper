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
#include <System/InputRules.h>
#include <PsgLib\DeckRebarData.h>
#include <LRFD\RebarPool.h>
#include <WBFLTools\StructuredStorageComAdapter.h>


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

HRESULT CDeckRebarData::Save(IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   HRESULT hr = S_OK;

   pStrSave->BeginUnit(_T("DeckRebar"),3.0);

   pStrSave->put_Property(_T("TopCover"),CComVariant(TopCover));
   pStrSave->put_Property(_T("TopLumpSumArea"),CComVariant(TopLumpSum));
   pStrSave->put_Property(_T("TopRebarType"),CComVariant(+TopRebarType));
   pStrSave->put_Property(_T("TopRebarGrade"),CComVariant(+TopRebarGrade));
   pStrSave->put_Property(_T("TopRebarSize"),CComVariant(+TopRebarSize));
   pStrSave->put_Property(_T("TopSpacing"),CComVariant(TopSpacing));

   pStrSave->put_Property(_T("BottomCover"),CComVariant(BottomCover));
   pStrSave->put_Property(_T("BottomLumpSumArea"),CComVariant(BottomLumpSum));
   pStrSave->put_Property(_T("BottomRebarType"),CComVariant(+BottomRebarType));
   pStrSave->put_Property(_T("BottomRebarGrade"),CComVariant(+BottomRebarGrade));
   pStrSave->put_Property(_T("BottomRebarSize"),CComVariant(+BottomRebarSize));
   pStrSave->put_Property(_T("BottomSpacing"),CComVariant(BottomSpacing));

   pStrSave->put_Property(_T("NegMomentCount"),CComVariant((long)NegMomentRebar.size()));
   std::vector<NegMomentRebarData>::iterator iter;
   for ( iter = NegMomentRebar.begin(); iter != NegMomentRebar.end(); iter++ )
   {
      NegMomentRebarData& rebar = *iter;
      pStrSave->BeginUnit(_T("NegMomentRebar"),1.0);

      pStrSave->put_Property(_T("Pier"),CComVariant(rebar.PierIdx));
      pStrSave->put_Property(_T("Mat"),CComVariant(rebar.Mat));
      pStrSave->put_Property(_T("LumpSumArea"),CComVariant(rebar.LumpSum));
      pStrSave->put_Property(_T("RebarType"),CComVariant(+rebar.RebarType));
      pStrSave->put_Property(_T("RebarGrade"),CComVariant(+rebar.RebarGrade));
      pStrSave->put_Property(_T("RebarSize"),CComVariant(+rebar.RebarSize));
      pStrSave->put_Property(_T("Spacing"),CComVariant(rebar.Spacing));
      pStrSave->put_Property(_T("LeftCutoff"),CComVariant(rebar.LeftCutoff));
      pStrSave->put_Property(_T("RightCutoff"),CComVariant(rebar.RightCutoff));

      pStrSave->EndUnit();
   }

   pStrSave->EndUnit();

   return hr;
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

HRESULT CDeckRebarData::Load(IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   USES_CONVERSION;
   HRESULT hr = S_OK;

   pStrLoad->BeginUnit(_T("DeckRebar"));

   CComVariant var;

   Float64 version;
   pStrLoad->get_Version(&version);

   if ( 2.0 == version )
   {
      var.vt = VT_BSTR;
      WBFL::Tools::ReadRequired(pStrLoad, _T("RebarType"),&var);
      std::_tstring strRebarMaterial = OLE2T(var.bstrVal);
   }

   var.vt = VT_R8;
   WBFL::Tools::ReadRequired(pStrLoad, _T("TopCover"),&var);
   TopCover = var.dblVal;

   WBFL::Tools::ReadRequired(pStrLoad, _T("TopLumpSumArea"),&var);
   TopLumpSum = var.dblVal;

   if ( version < 3 )
   {
      CStructuredLoad load(pStrLoad);
      auto bar = WBFL::LRFD::RebarPool::ReadOldRebar(&load, _T("TopRebarKey"));
      TopRebarGrade = bar.Grade;
      TopRebarType = bar.Type;
      TopRebarSize = bar.Size;
   }
   else
   {
      var.vt = VT_I4;
      WBFL::Tools::ReadRequired(pStrLoad, _T("TopRebarType"),&var);
      TopRebarType = WBFL::Materials::Rebar::Type(var.lVal);

      WBFL::Tools::ReadRequired(pStrLoad, _T("TopRebarGrade"),&var);
      TopRebarGrade = WBFL::Materials::Rebar::Grade(var.lVal);

      WBFL::Tools::ReadRequired(pStrLoad, _T("TopRebarSize"),&var);
      TopRebarSize = WBFL::Materials::Rebar::Size(var.lVal);
   }

   var.vt = VT_R8;
   WBFL::Tools::ReadRequired(pStrLoad, _T("TopSpacing"),&var);
   TopSpacing = var.dblVal;

   WBFL::Tools::ReadRequired(pStrLoad, _T("BottomCover"),&var);
   BottomCover = var.dblVal;

   WBFL::Tools::ReadRequired(pStrLoad, _T("BottomLumpSumArea"),&var);
   BottomLumpSum = var.dblVal;


   if ( version < 3 )
   {
      CStructuredLoad load(pStrLoad);
      auto bar = WBFL::LRFD::RebarPool::ReadOldRebar(&load, _T("BottomRebarKey"));
      BottomRebarGrade = bar.Grade;
      BottomRebarType = bar.Type;
      BottomRebarSize = bar.Size;
   }
   else
   {
      var.vt = VT_I4;
      WBFL::Tools::ReadRequired(pStrLoad, _T("BottomRebarType"),&var);
      BottomRebarType = WBFL::Materials::Rebar::Type(var.lVal);

      WBFL::Tools::ReadRequired(pStrLoad, _T("BottomRebarGrade"),&var);
      BottomRebarGrade = WBFL::Materials::Rebar::Grade(var.lVal);

      WBFL::Tools::ReadRequired(pStrLoad, _T("BottomRebarSize"),&var);
      BottomRebarSize = WBFL::Materials::Rebar::Size(var.lVal);
   }

   var.vt = VT_R8;
   WBFL::Tools::ReadRequired(pStrLoad, _T("BottomSpacing"),&var);
   BottomSpacing = var.dblVal;

   var.vt = VT_INDEX;
   WBFL::Tools::ReadRequiredCount(pStrLoad, _T("NegMomentCount"), &var);
   IndexType count = VARIANT2INDEX(var);
   NegMomentRebar.clear();

   for ( IndexType i = 0; i < count; i++ )
   {
      NegMomentRebarData rebar;
      pStrLoad->BeginUnit(_T("NegMomentRebar"));

      var.vt = VT_I2;
      WBFL::Tools::ReadRequired(pStrLoad, _T("Pier"),&var);
      rebar.PierIdx = var.iVal;

      WBFL::Tools::ReadRequired(pStrLoad, _T("Mat"),&var);
      rebar.Mat = (RebarMat)var.iVal;

      var.vt = VT_R8;
      WBFL::Tools::ReadRequired(pStrLoad, _T("LumpSumArea"),&var);
      rebar.LumpSum = var.dblVal;

      if ( version < 3 )
      {
         CStructuredLoad load(pStrLoad);
         auto bar = WBFL::LRFD::RebarPool::ReadOldRebar(&load, _T("RebarKey"));
         rebar.RebarGrade = bar.Grade;
         rebar.RebarType = bar.Type;
         rebar.RebarSize = bar.Size;
      }
      else
      {
         var.vt = VT_I4;
         WBFL::Tools::ReadRequired(pStrLoad, _T("RebarType"),&var);
         rebar.RebarType = WBFL::Materials::Rebar::Type(var.lVal);

         WBFL::Tools::ReadRequired(pStrLoad, _T("RebarGrade"),&var);
         rebar.RebarGrade = WBFL::Materials::Rebar::Grade(var.lVal);

         WBFL::Tools::ReadRequired(pStrLoad, _T("RebarSize"),&var);
         rebar.RebarSize = WBFL::Materials::Rebar::Size(var.lVal);
      }

      var.vt = VT_R8;
      WBFL::Tools::ReadRequired(pStrLoad, _T("Spacing"),&var);
      rebar.Spacing = var.dblVal;

      WBFL::Tools::ReadRequired(pStrLoad, _T("LeftCutoff"),&var);
      rebar.LeftCutoff = var.dblVal;

      WBFL::Tools::ReadRequired(pStrLoad, _T("RightCutoff"),&var);
      rebar.RightCutoff = var.dblVal;

      pStrLoad->EndUnit();

      NegMomentRebar.push_back(rebar);
   }

   pStrLoad->EndUnit();

   return hr;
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
