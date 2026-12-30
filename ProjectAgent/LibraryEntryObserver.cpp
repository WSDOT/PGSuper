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
#include "LibraryEntryObserver.h"
#include <EAF/EAFStatusCenter.h>
#include "ProjectAgent.h"
#include "ProjectAgentImp.h"
#include <algorithm>
#include <utility>
#include <System\Flags.h>
#include <System\Logger.h>

/****************************************************************************
CLASS
   pgsLibraryEntryObserver
****************************************************************************/


////////////////////////// PUBLIC     ///////////////////////////////////////

//======================== LIFECYCLE  =======================================
pgsLibraryEntryObserver::pgsLibraryEntryObserver(CProjectAgentImp* pAgent)
{
   m_pAgent = pAgent;
}

pgsLibraryEntryObserver::~pgsLibraryEntryObserver()
{
}

//======================== OPERATORS  =======================================
//======================== OPERATIONS =======================================

// The entries are changed in an edit of the project (CProjectAgentImp::ChangeLibraries). So what these functions change in the project is
// put back with the entry if something fails, and is in the same step of the Undo list: the project has the names of the entries it uses.
// The edit marks the document as modified. It fires the events when it is committed.

namespace
{
   /// Holds the events while an entry is handled. An exception cancels them, so the count of the holds is right again.
   class HeldEvents
   {
   public:
      explicit HeldEvents(CProjectAgentImp* pAgent) : m_pAgent(pAgent) { m_pAgent->HoldEvents(); }
      ~HeldEvents()
      {
         if (m_pAgent)
         {
            try
            {
               m_pAgent->CancelPendingEvents();
            }
            catch (...) // conformance: another exception is on its way, and the edit is going to be rolled back
            {
               WBFL::System::Logger::Exception(_T("PGS.Edits"), std::current_exception(), WBFL::System::LogSeverity::Error);
            }
         }
      }
      HeldEvents(const HeldEvents&) = delete;
      HeldEvents& operator=(const HeldEvents&) = delete;

      void Fire() { std::exchange(m_pAgent, nullptr)->FirePendingEvents(); }

   private:
      CProjectAgentImp* m_pAgent;
   };

   bool IsRenamed(Int32 hint) { return WBFL::System::IsAnySet(hint, WBFL::Library::Hint_EntryRenamed); }
   bool IsEdited(Int32 hint) { return WBFL::System::IsAnySet(hint, WBFL::Library::Hint_EntryEdited); }

   template <class Function>
   void ForEachGirder(CBridgeDescription2& bridge, Function function)
   {
      for (GroupIndexType grpIdx = 0; grpIdx < bridge.GetGirderGroupCount(); grpIdx++)
      {
         auto* pGroup = bridge.GetGirderGroup(grpIdx);
         for (GirderIndexType gdrIdx = 0; gdrIdx < pGroup->GetGirderCount(); gdrIdx++)
         {
            function(*pGroup->GetGirder(gdrIdx));
         }
      }
   }
}

void pgsLibraryEntryObserver::Update(ConcreteLibraryEntry& subject, Int32 hint)
{
   // no action required: the project copies the values of a concrete entry when it is selected
}

void pgsLibraryEntryObserver::Update(GirderLibraryEntry& subject, Int32 hint)
{
   HeldEvents events(m_pAgent);
   if (IsRenamed(hint))
   {
      auto& bridge = m_pAgent->m_BridgeDescription;
      if (bridge.GetGirderLibraryEntry() == &subject)
      {
         bridge.RenameGirder(subject.GetName().c_str());
      }

      for (GroupIndexType grpIdx = 0; grpIdx < bridge.GetGirderGroupCount(); grpIdx++)
      {
         CGirderGroupData* pGirderGroup = bridge.GetGirderGroup(grpIdx);
         GroupIndexType nGirderTypeGroups = pGirderGroup->GetGirderTypeGroupCount();
         for ( GroupIndexType gdrGroupIdx = 0; gdrGroupIdx < nGirderTypeGroups; gdrGroupIdx++ )
         {
            GirderIndexType firstGdrIdx,lastGdrIdx;
            std::_tstring strGirderName;
            pGirderGroup->GetGirderTypeGroup(gdrGroupIdx,&firstGdrIdx,&lastGdrIdx,&strGirderName);

            if (pGirderGroup->GetGirderLibraryEntry(firstGdrIdx) == &subject )
            {
               pGirderGroup->RenameGirder(gdrGroupIdx, subject.GetName().c_str());
            }
         }
      }

      m_pAgent->Fire_BridgeChanged(); // if we had a lessor event, we should fire that
                                      // need to fire something so that the bridge view tooltips
                                      // are updated to display the correct name
   }

   if (IsEdited(hint))
   {
      ClearStatusItems();

      // make sure changed library data is compatible with current project data
      m_pAgent->DealWithGirderLibraryChanges(true);

      m_pAgent->Fire_BridgeChanged();
   }
   events.Fire();
}

void pgsLibraryEntryObserver::Update(SpecLibraryEntry& subject, Int32 hint)
{
   HeldEvents events(m_pAgent);
   if (IsRenamed(hint))
   {
      m_pAgent->m_Specification.Name = subject.GetName();
      m_pAgent->SpecificationRenamed();
   }

   if (IsEdited(hint))
   {
      ClearStatusItems();
      m_pAgent->SpecificationChanged(true);
   }
   events.Fire();
}

void pgsLibraryEntryObserver::Update(RatingLibraryEntry& subject, Int32 hint)
{
   HeldEvents events(m_pAgent);
   if (IsRenamed(hint))
   {
      m_pAgent->m_Rating.Name = subject.GetName();
   }

   if (IsEdited(hint))
   {
      ClearStatusItems();
      m_pAgent->UseRatingEdition(); // the user can have selected another edition
      m_pAgent->RatingSpecificationChanged(true);
   }
   events.Fire();
}

void pgsLibraryEntryObserver::Update(TrafficBarrierEntry& subject, Int32 hint)
{
   HeldEvents events(m_pAgent);
   if (IsRenamed(hint))
   {
      for (auto* pRailing : { m_pAgent->m_BridgeDescription.GetLeftRailingSystem(), m_pAgent->m_BridgeDescription.GetRightRailingSystem() })
      {
         if (pRailing->GetExteriorRailing() == &subject) pRailing->strExteriorRailing = subject.GetName();
         if (pRailing->GetInteriorRailing() == &subject) pRailing->strInteriorRailing = subject.GetName();
      }
   }

   if (IsEdited(hint))
   {
      ClearStatusItems();
      m_pAgent->Fire_BridgeChanged();
   }
   events.Fire();
}

void pgsLibraryEntryObserver::Update(LiveLoadLibraryEntry& subject, Int32 hint)
{
   HeldEvents events(m_pAgent);
   if (IsRenamed(hint))
   {
      std::_tstring strOldName;
      for (auto& selections : m_pAgent->m_LiveLoads.SelectedLiveLoads)
      {
         auto found = std::find_if(selections.begin(), selections.end(), [&subject](const auto& selection) { return selection.pEntry == &subject; });
         if (found != selections.end())
         {
            auto selection = *found;
            strOldName = selection.EntryName;

            selections.erase(found); // the live loads are sorted by their names, so it is removed and inserted again
            selection.EntryName = subject.GetName();
            selections.insert(selection);
         }
      }

      if (!strOldName.empty())
      {
         m_pAgent->Fire_LiveLoadNameChanged(strOldName.c_str(), subject.GetName().c_str());
      }
   }

   if (IsEdited(hint))
   {
      ClearStatusItems();
      m_pAgent->Fire_LiveLoadChanged();
   }
   events.Fire();
}

void pgsLibraryEntryObserver::Update(DuctLibraryEntry& subject,Int32 hint)
{
   HeldEvents events(m_pAgent);
   if (IsRenamed(hint))
   {
      ForEachGirder(m_pAgent->m_BridgeDescription, [&subject](CSplicedGirderData& girder)
      {
         CPTData* pPTData = girder.GetPostTensioning();
         for (DuctIndexType ductIdx = 0; ductIdx < pPTData->GetDuctCount(); ductIdx++)
         {
            CDuctData* pDuct = pPTData->GetDuct(ductIdx);
            if (pDuct->pDuctLibEntry == &subject) pDuct->Name = subject.GetName();
         }

         // the ducts of the tendons that are installed in the segments at the plant
         for (SegmentIndexType segIdx = 0; segIdx < girder.GetSegmentCount(); segIdx++)
         {
            auto& tendons = girder.GetSegment(segIdx)->Tendons;
            for (DuctIndexType ductIdx = 0; ductIdx < tendons.GetDuctCount(); ductIdx++)
            {
               auto* pDuct = tendons.GetDuct(ductIdx);
               if (pDuct->pDuctLibEntry == &subject) pDuct->Name = subject.GetName();
            }
         }
      });
   }

   if (IsEdited(hint))
   {
      ClearStatusItems();
      m_pAgent->Fire_BridgeChanged();
   }
   events.Fire();
}

void pgsLibraryEntryObserver::Update(HaulTruckLibraryEntry& subject,Int32 hint)
{
   HeldEvents events(m_pAgent);
   if (IsRenamed(hint))
   {
      ForEachGirder(m_pAgent->m_BridgeDescription, [&subject](CSplicedGirderData& girder)
      {
         for (SegmentIndexType segIdx = 0; segIdx < girder.GetSegmentCount(); segIdx++)
         {
            auto& handling = girder.GetSegment(segIdx)->HandlingData;
            if (handling.pHaulTruckLibraryEntry == &subject) handling.HaulTruckName = subject.GetName();
         }
      });
   }

   if (IsEdited(hint))
   {
      ClearStatusItems();
      m_pAgent->Fire_BridgeChanged();
   }
   events.Fire();
}

//======================== ACCESS     =======================================
void pgsLibraryEntryObserver::SetAgent(CProjectAgentImp* pAgent)
{
   m_pAgent = pAgent;
}

void pgsLibraryEntryObserver::ClearStatusItems()
{
   GET_IFACE2(m_pAgent->m_pBroker,IEAFStatusCenter,pStatusCenter);
   pStatusCenter->RemoveByStatusGroupID(m_pAgent->m_StatusGroupID);
}

