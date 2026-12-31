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
#include "ProjectEditCheck.h"
#include <PsgLib/LibraryManager.h>
#include <PsgLib/PGSExceptions.h>
#include <cmath>

namespace
{
   std::_tstring ToString(IndexType idx) { return std::to_wstring(idx); }

   // The numbers in the messages start at 0, as in the call, because it is who wrote the call that has to find the mistake
   [[noreturn]] void ThrowNoSuch(LPCTSTR what, IndexType idx, IndexType count)
   {
      PGS_THROW_INPUT(InvalidValue, std::_tstring(_T("There isn't a ")) + what + _T(" with index ") + ToString(idx) + _T(". The bridge has ") + ToString(count) + _T(", starting at 0."),
         { {what, idx}, {_T("count"), count} });
   }

   void CheckIndex(LPCTSTR what, IndexType idx, IndexType count)
   {
      if (idx == INVALID_INDEX || count <= idx) ThrowNoSuch(what, idx, count);
   }

   [[noreturn]] void ThrowNoSuchID(LPCTSTR what, IDType id)
   {
      PGS_THROW_INPUT(InvalidValue, std::_tstring(_T("The bridge doesn't have the ")) + what + _T(" with ID ") + std::to_wstring(id) + _T("."), { {what, id} });
   }
}

void CProjectEditCheck::Span(SpanIndexType spanIdx) const { CheckIndex(_T("span"), spanIdx, m_Bridge.GetSpanCount()); }
void CProjectEditCheck::Pier(PierIndexType pierIdx) const { CheckIndex(_T("pier"), pierIdx, m_Bridge.GetPierCount()); }
void CProjectEditCheck::TemporarySupport(SupportIndexType tsIdx) const { CheckIndex(_T("temporary support"), tsIdx, m_Bridge.GetTemporarySupportCount()); }
void CProjectEditCheck::Group(GroupIndexType grpIdx) const { CheckIndex(_T("girder group"), grpIdx, m_Bridge.GetGirderGroupCount()); }

void CProjectEditCheck::PierID(PierIDType pierID) const
{
   if (m_Bridge.FindPier(pierID) == nullptr) ThrowNoSuchID(_T("pier"), pierID);
}

void CProjectEditCheck::TemporarySupportID(SupportIDType tsID) const
{
   if (m_Bridge.FindTemporarySupport(tsID) == nullptr) ThrowNoSuchID(_T("temporary support"), tsID);
}

void CProjectEditCheck::Girder(const CGirderKey& girderKey) const
{
   Group(girderKey.groupIndex);
   CheckIndex(_T("girder"), girderKey.girderIndex, m_Bridge.GetGirderGroup(girderKey.groupIndex)->GetGirderCount());
}

void CProjectEditCheck::GirderInSpan(SpanIndexType spanIdx, GirderIndexType gdrIdx) const
{
   Span(spanIdx);
   CheckIndex(_T("girder"), gdrIdx, m_Bridge.GetGirderGroup(m_Bridge.GetSpan(spanIdx))->GetGirderCount());
}

void CProjectEditCheck::GirderAtPier(PierIndexType pierIdx, pgsTypes::PierFaceType face, GirderIndexType gdrIdx) const
{
   Pier(pierIdx);
   const auto* pPier = m_Bridge.GetPier(pierIdx);
   const auto* pGroup = pPier->GetGirderGroup(face);
   CheckIndex(_T("girder"), gdrIdx, pGroup ? pGroup->GetGirderCount() : 0);
}

void CProjectEditCheck::Segment(const CSegmentKey& segmentKey) const
{
   Girder(segmentKey);
   CheckIndex(_T("segment"), segmentKey.segmentIndex, m_Bridge.GetGirderGroup(segmentKey.groupIndex)->GetGirder(segmentKey.girderIndex)->GetSegmentCount());
}

void CProjectEditCheck::ClosureJoint(const CClosureKey& closureKey) const
{
   Segment(closureKey);
   if (m_Bridge.GetSegment(closureKey)->GetClosureJoint(pgsTypes::metEnd) == nullptr)
   {
      PGS_THROW_INPUT(InvalidValue, _T("There isn't a closure joint at the end of this segment."), { {_T("group"), closureKey.groupIndex}, {_T("girder"), closureKey.girderIndex}, {_T("segment"), closureKey.segmentIndex} });
   }
}

void CProjectEditCheck::ClosureJoint(GroupIndexType grpIdx, IndexType closureIdx) const
{
   Group(grpIdx);
   CheckIndex(_T("closure joint"), closureIdx, m_Bridge.GetGirderGroup(grpIdx)->GetGirder(0)->GetClosureJointCount());
}

void CProjectEditCheck::Duct(const CGirderKey& girderKey, DuctIndexType ductIdx) const
{
   Girder(girderKey);
   CheckIndex(_T("duct"), ductIdx, m_Bridge.GetGirderGroup(girderKey.groupIndex)->GetGirder(girderKey.girderIndex)->GetPostTensioning()->GetDuctCount());
}

void CProjectEditCheck::BoundaryPier(PierIndexType pierIdx) const
{
   Pier(pierIdx);
   if (!m_Bridge.GetPier(pierIdx)->IsBoundaryPier())
   {
      PGS_THROW_INPUT(InvalidValue, _T("This pier is within a girder group, so it needs a segment connection type and not a boundary condition type."), { {_T("pier"), pierIdx} });
   }
}

void CProjectEditCheck::InteriorPier(PierIndexType pierIdx) const
{
   Pier(pierIdx);
   if (!m_Bridge.GetPier(pierIdx)->IsInteriorPier())
   {
      PGS_THROW_INPUT(InvalidValue, _T("This pier is at the end of a girder group, so it needs a boundary condition type and not a segment connection type."), { {_T("pier"), pierIdx} });
   }
}

void CProjectEditCheck::LoadPlace(const CSpanKey& spanKey) const
{
   if (spanKey.spanIndex == ALL_SPANS)
   {
      if (spanKey.girderIndex != ALL_GIRDERS) CheckIndex(_T("girder"), spanKey.girderIndex, m_Bridge.GetMaxGirderCount());
   }
   else if (spanKey.girderIndex == ALL_GIRDERS)
   {
      Span(spanKey.spanIndex);
   }
   else
   {
      GirderInSpan(spanKey.spanIndex, spanKey.girderIndex);
   }
}

void CProjectEditCheck::Event(EventIndexType eventIdx) const { CheckIndex(_T("event"), eventIdx, m_Bridge.GetTimelineManager()->GetEventCount()); }

void CProjectEditCheck::EventID(EventIDType eventID) const
{
   if (eventID == INVALID_ID || m_Bridge.GetTimelineManager()->GetEventIndex(eventID) == INVALID_INDEX) ThrowNoSuchID(_T("event"), eventID);
}

void CProjectEditCheck::EventOrNone(EventIndexType eventIdx) const
{
   if (eventIdx != INVALID_INDEX) Event(eventIdx);
}

void CProjectEditCheck::TimelineResult(int result) const
{
   if (result != TLM_SUCCESS)
   {
      auto message = m_Bridge.GetTimelineManager()->GetErrorMessage(result);
      message.erase(message.find_last_not_of(_T(" \r\n")) + 1); // the messages end with empty lines for a message box
      PGS_THROW_INPUT(BridgeCantBeBuilt, message, { {_T("code"), result} });
   }
}

void CProjectEditCheck::Column(PierIndexType pierIdx, ColumnIndexType colIdx) const
{
   Pier(pierIdx);
   CheckIndex(_T("column"), colIdx, m_Bridge.GetPier(pierIdx)->GetColumnCount());
}

void CProjectEditCheck::PointLoad(IndexType idx) const { CheckIndex(_T("point load"), idx, m_Loads.GetPointLoadCount()); }
void CProjectEditCheck::DistributedLoad(IndexType idx) const { CheckIndex(_T("distributed load"), idx, m_Loads.GetDistributedLoadCount()); }
void CProjectEditCheck::MomentLoad(IndexType idx) const { CheckIndex(_T("moment load"), idx, m_Loads.GetMomentLoadCount()); }

void CProjectEditCheck::PointLoadID(LoadIDType loadID) const
{
   if (m_Loads.FindPointLoad(loadID) == nullptr) ThrowNoSuchID(_T("point load"), loadID);
}

void CProjectEditCheck::DistributedLoadID(LoadIDType loadID) const
{
   if (m_Loads.FindDistributedLoad(loadID) == nullptr) ThrowNoSuchID(_T("distributed load"), loadID);
}

void CProjectEditCheck::MomentLoadID(LoadIDType loadID) const
{
   if (m_Loads.FindMomentLoad(loadID) == nullptr) ThrowNoSuchID(_T("moment load"), loadID);
}

void CProjectEditCheck::GirderEntry(const std::_tstring& name) const { LibraryEntry(m_pLibraries->GetGirderLibrary(), name); }
void CProjectEditCheck::HaulTruckEntry(const std::_tstring& name) const { LibraryEntry(*m_pLibraries->GetHaulTruckLibrary(), name); }
void CProjectEditCheck::SpecificationEntry(const std::_tstring& name) const { LibraryEntry(*m_pLibraries->GetSpecLibrary(), name); }
void CProjectEditCheck::RatingEntry(const std::_tstring& name) const { LibraryEntry(*m_pLibraries->GetRatingLibrary(), name); }
void CProjectEditCheck::LiveLoadEntry(const std::_tstring& name) const { LibraryEntry(*m_pLibraries->GetLiveLoadLibrary(), name); }

void CProjectEditCheck::LibraryEntry(const WBFL::Library::ILibrary& library, const std::_tstring& name)
{
   if (!library.IsEntry(name.c_str()))
   {
      PGS_THROW_INPUT(UnknownLibraryEntry, _T("The ") + library.GetDisplayName() + _T(" library doesn't have an entry named \"") + name + _T("\"."), { {_T("name"), name} });
   }
}

void CProjectEditCheck::Number(Float64 value, LPCTSTR what)
{
   if (!std::isfinite(value)) PGS_THROW_INPUT(InvalidValue, std::_tstring(_T("The ")) + what + _T(" must be a number."), { {what, value} });
}

void CProjectEditCheck::NotNegative(Float64 value, LPCTSTR what)
{
   Number(value, what);
   if (value < 0) PGS_THROW_INPUT(InvalidValue, std::_tstring(_T("The ")) + what + _T(" can't be negative."), { {what, value} });
}

void CProjectEditCheck::Positive(Float64 value, LPCTSTR what)
{
   Number(value, what);
   if (value <= 0) PGS_THROW_INPUT(InvalidValue, std::_tstring(_T("The ")) + what + _T(" must be greater than zero."), { {what, value} });
}

void CProjectEditCheck::InRange(Float64 value, Float64 min, Float64 max, LPCTSTR what)
{
   Number(value, what);
   if (value < min || max < value)
   {
      std::_tostringstream os;
      os << _T("The ") << what << _T(" must be between ") << min << _T(" and ") << max << _T(".");
      PGS_THROW_INPUT(InvalidValue, os.str(), { {what, value} });
   }
}

void CProjectEditCheck::EnumIndexValue(Int64 value, Int64 count, LPCTSTR what)
{
   if (value < 0 || count <= value) PGS_THROW_INPUT(InvalidValue, std::_tstring(_T("This isn't a ")) + what + _T(" that has this setting."), { {what, value} });
}
