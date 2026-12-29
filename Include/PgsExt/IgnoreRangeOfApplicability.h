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

#pragma once

#include <EAF/Broker.h>
#include <IFace/Project.h>
#include <AgentTools.h>
#include <memory>

/// Ignores the range of applicability of the live load distribution factor equations while it exists.
///
/// The jacking force at which a strand reaches its stress limit needs losses. Losses need an analysis model of the bridge, and that needs
/// live load distribution factors. If the bridge is outside of the range of applicability, and the project enforces it, they can't be
/// computed, and a dialog that only needs the jacking force would fail. The same is true for design.
///
/// The change is an edit that is never committed. So the agents don't hear of it, they keep their results, and it isn't in the Undo list.
class CIgnoreRangeOfApplicability
{
public:
   explicit CIgnoreRangeOfApplicability(const std::shared_ptr<WBFL::EAF::Broker>& pBroker)
   {
      GET_IFACE2(pBroker, ILiveLoads, pLiveLoads);
      if (pLiveLoads->GetRangeOfApplicabilityAction() == WBFL::LRFD::RangeOfApplicabilityAction::Enforce)
      {
         GET_IFACE2(pBroker, IProjectEdit, pProjectEdit);
         m_pEdit.reset(new WBFL::EAF::EditScope(pProjectEdit->Edit(_T("Ignore range of applicability"))));
         pLiveLoads->SetRangeOfApplicabilityAction(WBFL::LRFD::RangeOfApplicabilityAction::Ignore);
      }
   }

   CIgnoreRangeOfApplicability(const CIgnoreRangeOfApplicability&) = delete;
   CIgnoreRangeOfApplicability& operator=(const CIgnoreRangeOfApplicability&) = delete;

private:
   std::unique_ptr<WBFL::EAF::EditScope> m_pEdit; // puts the project back as it ends
};
