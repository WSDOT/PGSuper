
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

// EngAgentImp.cpp : Implementation of CEngAgentImp
#include "stdafx.h"
#include "DistributionFactorInput.h"

#include <AgentTools.h>
#include <IFace\Project.h>
#include <PsgLib\BridgeDescription2.h>
#include <PsgLib\PGSExceptions.h>
#include <System\Checks.h>
#include <algorithm>
#include <cmath>

namespace
{
   // zero if there isn't a span
   GirderIndexType GetGirderCount(const CBridgeDescription2& bridge, const CSpanData2* pSpan)
   {
      return pSpan ? bridge.GetGirderGroup(pSpan)->GetGirderCount() : 0;
   }

   bool Exists(const CBridgeDescription2& bridge, const CSpanKey& key)
   {
      return key.spanIndex < bridge.GetSpanCount() && key.girderIndex < GetGirderCount(bridge, bridge.GetSpan(key.spanIndex));
   }

   bool Exists(const CBridgeDescription2& bridge, const PierDistributionFactors& row)
   {
      if (bridge.GetPierCount() <= row.Pier) return false;
      const auto* pPier = bridge.GetPier(row.Pier);
      return row.Girder < (std::max)(GetGirderCount(bridge, pPier->GetPrevSpan()), GetGirderCount(bridge, pPier->GetNextSpan()));
   }

   // Negative moments are only entered where the girders are continuous or integral with the pier
   bool HasNegativeMoment(const CPierData2& pier)
   {
      bool bBack, bAhead;
      pier.IsIntegral(&bBack, &bAhead);
      return pier.IsContinuous() || bBack || bAhead;
   }

   bool HasNegativeMoment(const CSpanData2& span)
   {
      const auto* pPrevPier = span.GetPrevPier();
      const auto* pNextPier = span.GetNextPier();
      bool bUnused, bAheadOfPrev, bBackOfNext;
      pPrevPier->IsIntegral(&bUnused, &bAheadOfPrev);
      pNextPier->IsIntegral(&bBackOfNext, &bUnused);
      return pPrevPier->IsContinuous() || pNextPier->IsContinuous() || bAheadOfPrev || bBackOfNext;
   }

   Float64 Round(Float64 value) { return std::round(value * 1.0e4) / 1.0e4; }

   void CheckFactors(const DistributionFactorPair& factors)
   {
      for (auto value : { factors.Strength, factors.Fatigue })
      {
         if (!std::isfinite(value) || value < 0)
         {
            PGS_THROW_INPUT(InvalidValue, _T("A live load distribution factor can't be negative."), { { _T("factor"), value } });
         }
      }
   }
}

DistributionFactorTable PGS::DistributionFactorInput::GetAllRows(const std::shared_ptr<WBFL::EAF::Broker>& pBroker)
{
   GET_IFACE2(pBroker, IBridgeDescription, pIBridgeDesc);
   const auto& bridge = *pIBridgeDesc->GetBridgeDescription();

   DistributionFactorTable rows;
   for (SpanIndexType spanIdx = 0; spanIdx < bridge.GetSpanCount(); spanIdx++)
   {
      const auto nGirders = GetGirderCount(bridge, bridge.GetSpan(spanIdx));
      for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++) rows.Spans.push_back({ CSpanKey(spanIdx, gdrIdx) });
   }

   for (PierIndexType pierIdx = 0; pierIdx < bridge.GetPierCount(); pierIdx++)
   {
      for (PierDistributionFactors row{ pierIdx, 0 }; Exists(bridge, row); row.Girder++) rows.Piers.push_back(row);
   }
   return rows;
}

DistributionFactorTable PGS::DistributionFactorInput::Calculate(const std::shared_ptr<WBFL::EAF::Broker>& pBroker, pgsTypes::DistributionFactorMethod method, WBFL::LRFD::RangeOfApplicabilityAction action, DistributionFactorTable rows)
{
   PRECONDITION(method != pgsTypes::DirectlyInput); // there is nothing to calculate

   GET_IFACE2(pBroker, IBridgeDescription, pIBridgeDesc);
   GET_IFACE2(pBroker, ILiveLoads, pLiveLoads);
   GET_IFACE2(pBroker, ILiveLoadDistributionFactors, pLLDF);
   GET_IFACE2(pBroker, IProjectEdit, pProjectEdit);

   const auto& bridge = *pIBridgeDesc->GetBridgeDescription();
   std::erase_if(rows.Spans, [&](const auto& row) { return !Exists(bridge, row.Span); });
   std::erase_if(rows.Piers, [&](const auto& row) { return !Exists(bridge, row); });

   // The project has the method while the factors are calculated, and is put back after that, also if they can't be calculated
   const auto useMethod = [&]
   {
      pIBridgeDesc->SetLiveLoadDistributionFactorMethod(method);
      if (method == pgsTypes::Calculated) pLiveLoads->SetRangeOfApplicabilityAction(action);
   };

   const auto calculate = [&]
   {
      // for a strength or service limit state, and for fatigue
      const auto both = [](const auto& getFactor) { return DistributionFactorPair{ Round(getFactor(pgsTypes::ServiceI)), Round(getFactor(pgsTypes::FatigueI)) }; };

      for (auto& row : rows.Spans)
      {
         row.NegativeMoment = both([&](auto ls) { return pLLDF->GetNegMomentDistFactor(row.Span, ls); });
         row.PositiveMoment = both([&](auto ls) { return pLLDF->GetMomentDistFactor(row.Span, ls); });
         row.Shear          = both([&](auto ls) { return pLLDF->GetShearDistFactor(row.Span, ls); });
      }

      const auto& currentBridge = *pIBridgeDesc->GetBridgeDescription();
      for (auto& row : rows.Piers)
      {
         // A factor that is entered for a pier has no back and ahead side, so use the larger one
         const auto* pPier = currentBridge.GetPier(row.Pier);
         row.NegativeMoment = both([&](auto ls)
         {
            Float64 factor = 0;
            if (row.Girder < GetGirderCount(currentBridge, pPier->GetPrevSpan())) factor = (std::max)(factor, pLLDF->GetNegMomentDistFactorAtPier(row.Pier, row.Girder, ls, pgsTypes::Back));
            if (row.Girder < GetGirderCount(currentBridge, pPier->GetNextSpan())) factor = (std::max)(factor, pLLDF->GetNegMomentDistFactorAtPier(row.Pier, row.Girder, ls, pgsTypes::Ahead));
            return factor;
         });
      }
   };

   pProjectEdit->TryOut(useMethod, calculate);
   return rows;
}

void PGS::DistributionFactorInput::Enter(const std::shared_ptr<WBFL::EAF::Broker>& pBroker, const DistributionFactorTable& factors)
{
   GET_IFACE2(pBroker, IBridgeDescription, pIBridgeDesc);
   GET_IFACE2(pBroker, ILiveLoads, pLiveLoads);
   GET_IFACE2(pBroker, IProjectEdit, pProjectEdit);

   auto bridge = *pIBridgeDesc->GetBridgeDescription();
   for (const auto& row : factors.Spans)
   {
      if (!Exists(bridge, row.Span)) PGS_THROW_INPUT(InvalidValue, _T("The distribution factors are for a girder that doesn't exist."), { { _T("span"), row.Span.spanIndex }, { _T("girder"), row.Span.girderIndex } });
      CheckFactors(row.PositiveMoment);
      CheckFactors(row.NegativeMoment);
      CheckFactors(row.Shear);

      auto* pSpan = bridge.GetSpan(row.Span.spanIndex);
      const auto gdrIdx = row.Span.girderIndex;
      const auto negative = HasNegativeMoment(*pSpan) ? row.NegativeMoment : DistributionFactorPair{ 1.0, 1.0 }; // 1.0 is what the window stores for a simple span
      pSpan->SetLLDFPosMoment(gdrIdx, pgsTypes::StrengthI, row.PositiveMoment.Strength);
      pSpan->SetLLDFPosMoment(gdrIdx, pgsTypes::FatigueI, row.PositiveMoment.Fatigue);
      pSpan->SetLLDFNegMoment(gdrIdx, pgsTypes::StrengthI, negative.Strength);
      pSpan->SetLLDFNegMoment(gdrIdx, pgsTypes::FatigueI, negative.Fatigue);
      pSpan->SetLLDFShear(gdrIdx, pgsTypes::StrengthI, row.Shear.Strength);
      pSpan->SetLLDFShear(gdrIdx, pgsTypes::FatigueI, row.Shear.Fatigue);
   }

   for (const auto& row : factors.Piers)
   {
      if (!Exists(bridge, row)) PGS_THROW_INPUT(InvalidValue, _T("The distribution factors are for a girder that doesn't exist."), { { _T("pier"), row.Pier }, { _T("girder"), row.Girder } });
      CheckFactors(row.NegativeMoment);

      auto* pPier = bridge.GetPier(row.Pier);
      if (HasNegativeMoment(*pPier))
      {
         pPier->SetLLDFNegMoment(row.Girder, pgsTypes::StrengthI, row.NegativeMoment.Strength);
         pPier->SetLLDFNegMoment(row.Girder, pgsTypes::FatigueI, row.NegativeMoment.Fatigue);
      }
   }
   bridge.SetDistributionFactorMethod(pgsTypes::DirectlyInput);

   auto edit = pProjectEdit->Edit(_T("Enter Live Load Distribution Factors"));
   pIBridgeDesc->SetBridgeDescription(bridge);
   pLiveLoads->SetRangeOfApplicabilityAction(WBFL::LRFD::RangeOfApplicabilityAction::Ignore); // as the choice in the Status Center did
   edit.Commit();
}

void PGS::DistributionFactorInput::SetMethod(const std::shared_ptr<WBFL::EAF::Broker>& pBroker, pgsTypes::DistributionFactorMethod method, WBFL::LRFD::RangeOfApplicabilityAction action)
{
   GET_IFACE2(pBroker, IBridgeDescription, pIBridgeDesc);
   GET_IFACE2(pBroker, ILiveLoads, pLiveLoads);
   GET_IFACE2(pBroker, IProjectEdit, pProjectEdit);

   auto edit = pProjectEdit->Edit(_T("Change Live Load Distribution Factor Method"));
   pIBridgeDesc->SetLiveLoadDistributionFactorMethod(method);
   pLiveLoads->SetRangeOfApplicabilityAction(action);
   edit.Commit();
}
