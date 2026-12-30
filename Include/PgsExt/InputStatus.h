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

#include <PgsExt\PgsExtExp.h>
#include <EAF\StatusEntry.h>
#include <PsgLib\Keys.h>
#include <memory>

namespace WBFL::EAF { class Broker; }

/// Status Center items about the input of a project, and the places in the input that they are for
namespace PGS
{
   using Severity = WBFL::System::ValidationSeverity;

   /// The parts of the input. PGSuper and PGSplice have a window for each of them, see CPGSuperDocProxyAgent::AddInputWindows.
   namespace InputPart
   {
      inline constexpr LPCTSTR Bridge = _T("PGS.Bridge");                         ///< Pages BRIDGEDLG_PAGE_xxx
      inline constexpr LPCTSTR Alignment = _T("PGS.Alignment");                   ///< Pages ALIGNMENTDLG_PAGE_xxx
      inline constexpr LPCTSTR Girder = _T("PGS.Girder");                         ///< IDs group, girder and segment. Without a segment, it is the entire girder. Pages GIRDERDLG_PAGE_xxx
      inline constexpr LPCTSTR ClosureJoint = _T("PGS.ClosureJoint");             ///< IDs group, girder and segment. Pages CLOSUREJOINTDLG_PAGE_xxx
      inline constexpr LPCTSTR Pier = _T("PGS.Pier");                             ///< ID pier. Pages PIERDLG_PAGE_xxx
      inline constexpr LPCTSTR Bearings = _T("PGS.Bearings");
      inline constexpr LPCTSTR DeckCasting = _T("PGS.DeckCasting");
      inline constexpr LPCTSTR LiveLoads = _T("PGS.LiveLoads");                   ///< The design live loads
      inline constexpr LPCTSTR ProjectCriteria = _T("PGS.ProjectCriteria");       ///< Page "Losses", or none
      inline constexpr LPCTSTR Library = _T("PGS.Library");
      inline constexpr LPCTSTR Timeline = _T("PGS.Timeline");
      inline constexpr LPCTSTR EffectiveFlangeWidth = _T("PGS.EffectiveFlangeWidth");
      inline constexpr LPCTSTR PointLoad = _T("PGS.PointLoad");                   ///< ID load, as in CPointLoadData::m_ID
      inline constexpr LPCTSTR DistributedLoad = _T("PGS.DistributedLoad");       ///< ID load
      inline constexpr LPCTSTR MomentLoad = _T("PGS.MomentLoad");                 ///< ID load
   }

   /// A part of the input that there is only one of
   PGSEXTFUNC WBFL::EAF::InputLocation MakeLocation(LPCTSTR part, LPCTSTR page = _T(""));

   /// A segment, or a girder if the key has no segment
   PGSEXTFUNC WBFL::EAF::InputLocation MakeGirderLocation(const CSegmentKey& segmentKey, LPCTSTR page);
   PGSEXTFUNC WBFL::EAF::InputLocation MakeClosureJointLocation(const CClosureKey& closureKey, LPCTSTR page);
   PGSEXTFUNC WBFL::EAF::InputLocation MakePierLocation(PierIndexType pierIdx, LPCTSTR page);
   PGSEXTFUNC WBFL::EAF::InputLocation MakeLoadLocation(LPCTSTR part, LoadIDType loadID);

   /// Gets an ID of a location, such as "pier". INVALID_INDEX if the location doesn't have it.
   PGSEXTFUNC IndexType GetLocationID(const WBFL::EAF::InputLocation& location, LPCTSTR name);
   PGSEXTFUNC CSegmentKey GetSegmentKey(const WBFL::EAF::InputLocation& location);

   /// False if the location is a part of another girder, so a report about this girder doesn't need the item
   PGSEXTFUNC bool IsRelatedTo(const WBFL::EAF::InputLocation& location, const CGirderKey& girderKey);

   /// @param rule identifies the problem for programs, such as "PGS.Girder.StrandDrape". It stays the same when the message changes.
   PGSEXTFUNC WBFL::EAF::StatusEntry CreateStatus(Severity severity, LPCTSTR rule, LPCTSTR message, std::optional<WBFL::EAF::InputLocation> location = std::nullopt);

   /// A user defined load that isn't used in the analysis. The load can be deleted from the item.
   /// @param part InputPart::PointLoad, DistributedLoad or MomentLoad
   PGSEXTFUNC WBFL::EAF::StatusEntry CreateLoadStatus(const std::weak_ptr<WBFL::EAF::Broker>& pBroker, LPCTSTR part, LoadIDType loadID, LPCTSTR rule, LPCTSTR message);
}
