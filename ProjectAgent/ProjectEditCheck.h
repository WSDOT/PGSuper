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

#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/LoadManager.h>
#include <string>

class psgLibraryManager;
namespace WBFL { namespace Library { class ILibrary; } }

/// Checks the arguments of the functions that change the project, before they change anything.
///
/// Each function throws PGS::XInput if the argument is wrong on its own: a pier that doesn't exist, a name that isn't in the library,
/// a length that isn't a number. If the whole bridge is needed to say what is wrong with a value, the rule is with the bridge data
/// (CBridgeDescription2::Validate), and is checked when the edit is committed.
///
/// A dialog checks its input first, so its user doesn't see these messages. They are for scripts, importers and extensions.
class CProjectEditCheck
{
public:
   CProjectEditCheck(const CBridgeDescription2& bridge, const CLoadManager& loads, psgLibraryManager* const& pLibraries) :
      m_Bridge(bridge), m_Loads(loads), m_pLibraries(pLibraries) {}

   // places in the bridge
   void Span(SpanIndexType spanIdx) const;
   void Pier(PierIndexType pierIdx) const;
   void PierID(PierIDType pierID) const;
   void Column(PierIndexType pierIdx, ColumnIndexType colIdx) const;
   void TemporarySupport(SupportIndexType tsIdx) const;
   void TemporarySupportID(SupportIDType tsID) const;
   void Group(GroupIndexType grpIdx) const;
   void Girder(const CGirderKey& girderKey) const;
   void GirderInSpan(SpanIndexType spanIdx, GirderIndexType gdrIdx) const;
   void GirderAtPier(PierIndexType pierIdx, pgsTypes::PierFaceType face, GirderIndexType gdrIdx) const;
   void Segment(const CSegmentKey& segmentKey) const;
   void ClosureJoint(const CClosureKey& closureKey) const; ///< the closure joint at the end of the segment
   void ClosureJoint(GroupIndexType grpIdx, IndexType closureIdx) const;
   void Duct(const CGirderKey& girderKey, DuctIndexType ductIdx) const;
   void BoundaryPier(PierIndexType pierIdx) const;
   void InteriorPier(PierIndexType pierIdx) const;

   /// Checks the place of a user defined load, which can be in all spans or on all girders
   void LoadPlace(const CSpanKey& spanKey) const;

   // events
   void Event(EventIndexType eventIdx) const;
   void EventID(EventIDType eventID) const;
   void EventOrNone(EventIndexType eventIdx) const; ///< INVALID_INDEX takes the activity out of the timeline
   void TimelineResult(int result) const; ///< the TLM_ code of a change to the timeline

   // user defined loads
   void PointLoad(IndexType idx) const;
   void PointLoadID(LoadIDType loadID) const;
   void DistributedLoad(IndexType idx) const;
   void DistributedLoadID(LoadIDType loadID) const;
   void MomentLoad(IndexType idx) const;
   void MomentLoadID(LoadIDType loadID) const;

   // names of library entries
   void GirderEntry(const std::_tstring& name) const;
   void HaulTruckEntry(const std::_tstring& name) const;
   void SpecificationEntry(const std::_tstring& name) const;
   void RatingEntry(const std::_tstring& name) const;
   void LiveLoadEntry(const std::_tstring& name) const;
   static void LibraryEntry(const WBFL::Library::ILibrary& library, const std::_tstring& name);

   // values. what is the name of the value in the message
   static void Number(Float64 value, LPCTSTR what); ///< not infinite, and not a NaN
   static void NotNegative(Float64 value, LPCTSTR what);
   static void Positive(Float64 value, LPCTSTR what);
   static void InRange(Float64 value, Float64 min, Float64 max, LPCTSTR what);

   /// Checks an enum value that is the index of an array with count values
   template <class E>
   static void EnumIndex(E value, IndexType count, LPCTSTR what) { EnumIndexValue((Int64)value, (Int64)count, what); }

private:
   const CBridgeDescription2& m_Bridge;
   const CLoadManager& m_Loads;
   psgLibraryManager* const& m_pLibraries; // a reference, because the agent gets its libraries later

   static void EnumIndexValue(Int64 value, Int64 count, LPCTSTR what);
};
