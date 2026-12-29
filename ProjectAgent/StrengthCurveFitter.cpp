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

#include "stdafx.h"
#include "StrengthCurveFitter.h"
#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/ClosureJointData.h>
#include <PsgLib/GirderLabel.h>
#include <System/Logger.h>
#include <format>

using Model = PrestressLossCriteria::TimeDependentConcreteModelType;

void CStrengthCurveFitter::Fit()
{
   const auto& timeline = *m_Bridge.GetTimelineManager();
   for (GroupIndexType grpIdx = 0; grpIdx < m_Bridge.GetGirderGroupCount(); grpIdx++)
   {
      auto* pGroup = m_Bridge.GetGirderGroup(grpIdx);
      for (GirderIndexType gdrIdx = 0; gdrIdx < pGroup->GetGirderCount(); gdrIdx++)
      {
         auto* pGirder = pGroup->GetGirder(gdrIdx);
         for (SegmentIndexType segIdx = 0; segIdx < pGirder->GetSegmentCount(); segIdx++)
         {
            auto& segment = *pGirder->GetSegment(segIdx);
            const auto age = timeline.GetEventByIndex(timeline.GetSegmentConstructionEventIndex(segment.GetID()))->GetConstructSegmentsActivity().GetTotalCuringDuration();
            segment.Material.Concrete.bBasePropertiesOnInitialValues = false;
            const auto fitted = segment.Material.Concrete.FitStrengthCurve(age);
            if (!fitted.ACI || !fitted.CEBFIP)
            {
               WBFL_LOG(_T("PGS.Project"), Warning, _T("{}: the strength curve can't be fitted for release at {} days. The coefficients are as they were."), pgsGirderLabel::GetSegmentLabel(segment.GetSegmentKey()), age);
            }
         }
      }
   }
}

IndexType CStrengthCurveFitter::Refit()
{
   IndexType nChanged = 0;
   ForEach([&](auto& concrete, auto age, const auto&) { if (concrete.RefitStrengthCurve(age, m_Model)) nChanged++; });
   return nChanged;
}

void CStrengthCurveFitter::Validate(WBFL::System::ValidationReport& report) const
{
   ForEach([&](auto& concrete, auto age, const auto& place)
   {
      if (concrete.IsStrengthCurveFittedForAnotherAge(age, m_Model))
      {
         const auto fitAge = m_Model == Model::CEBFIP ? concrete.CEBFIPFitAge : concrete.ACIFitAge;
         report.AddWarning(_T("PGS.Concrete.StrengthCurveFit"),
            std::format(_T("{}: The concrete strength curve has the initial strength at {} days, but it is needed at {} days. There isn't a curve with the initial strength at that age and f'c at 28 days. Check the curing time, the strengths, and the coefficients of the time-dependent concrete model."), place, fitAge, age),
            { {_T("fit age"), fitAge}, {_T("age"), age} });
      }
   });
}

void CStrengthCurveFitter::ForEach(const std::function<void(CConcreteMaterial& concrete, Float64 age, const std::_tstring& place)>& action) const
{
   const auto& timeline = *m_Bridge.GetTimelineManager();
   for (GroupIndexType grpIdx = 0; grpIdx < m_Bridge.GetGirderGroupCount(); grpIdx++)
   {
      auto* pGroup = m_Bridge.GetGirderGroup(grpIdx);
      for (GirderIndexType gdrIdx = 0; gdrIdx < pGroup->GetGirderCount(); gdrIdx++)
      {
         auto* pGirder = pGroup->GetGirder(gdrIdx);
         for (SegmentIndexType segIdx = 0; segIdx < pGirder->GetSegmentCount(); segIdx++)
         {
            auto& segment = *pGirder->GetSegment(segIdx);
            const auto eventIdx = timeline.GetSegmentConstructionEventIndex(segment.GetID());
            if (eventIdx != INVALID_INDEX) // the timeline can be incomplete while it is edited; that is another problem
            {
               action(segment.Material.Concrete, timeline.GetEventByIndex(eventIdx)->GetConstructSegmentsActivity().GetTotalCuringDuration(), pgsGirderLabel::GetSegmentLabel(segment.GetSegmentKey()));
            }

            if (auto* pClosure = segment.GetClosureJoint(pgsTypes::metEnd))
            {
               const auto closureEventIdx = timeline.GetCastClosureJointEventIndex(pClosure);
               if (closureEventIdx != INVALID_INDEX)
               {
                  action(pClosure->GetConcrete(), timeline.GetEventByIndex(closureEventIdx)->GetCastClosureJointActivity().GetTotalCuringDuration(), pgsGirderLabel::GetClosureLabel(pClosure->GetClosureKey()));
               }
            }
         }
      }
   }

   const auto deckEventIdx = timeline.GetCastDeckEventIndex();
   if (deckEventIdx != INVALID_INDEX && m_Bridge.GetDeckDescription()->GetDeckType() != pgsTypes::sdtNone)
   {
      action(m_Bridge.GetDeckDescription()->Concrete, timeline.GetEventByIndex(deckEventIdx)->GetCastDeckActivity().GetTotalCuringDuration(), _T("Deck"));
   }
}
