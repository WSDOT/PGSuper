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

#include <PgsExt\PgsExtLib.h>
#include <PgsExt\InputStatus.h>

#include <AgentTools.h>
#include <EAF\Broker.h>
#include <IFace\Project.h>
#include <System\Checks.h>
#include <algorithm>

using namespace WBFL::EAF;

namespace
{
   void AddKey(InputLocation& location, const CSegmentKey& key)
   {
      // Without an ID, the location is for all of them
      if (key.groupIndex != INVALID_INDEX) location.IDs.emplace_back(_T("group"), key.groupIndex);
      if (key.girderIndex != INVALID_INDEX) location.IDs.emplace_back(_T("girder"), key.girderIndex);
      if (key.segmentIndex != INVALID_INDEX) location.IDs.emplace_back(_T("segment"), key.segmentIndex);
   }

   void DeleteLoad(const std::shared_ptr<Broker>& pBroker, const std::_tstring& part, LoadIDType loadID)
   {
      GET_IFACE2(pBroker, IProjectEdit, pProjectEdit);
      GET_IFACE2(pBroker, IUserDefinedLoadData, pLoads);
      auto edit = pProjectEdit->Edit(_T("Delete Load"));
      if (part == PGS::InputPart::PointLoad) pLoads->DeletePointLoadByID(loadID);
      else if (part == PGS::InputPart::DistributedLoad) pLoads->DeleteDistributedLoadByID(loadID);
      else pLoads->DeleteMomentLoadByID(loadID);
      edit.Commit();
   }
}

InputLocation PGS::MakeLocation(LPCTSTR part, LPCTSTR page)
{
   return { part, {}, page };
}

InputLocation PGS::MakeGirderLocation(const CSegmentKey& segmentKey, LPCTSTR page)
{
   InputLocation location{ InputPart::Girder, {}, page };
   AddKey(location, segmentKey);
   return location;
}

InputLocation PGS::MakeClosureJointLocation(const CClosureKey& closureKey, LPCTSTR page)
{
   InputLocation location{ InputPart::ClosureJoint, {}, page };
   AddKey(location, closureKey);
   return location;
}

InputLocation PGS::MakePierLocation(PierIndexType pierIdx, LPCTSTR page)
{
   return { InputPart::Pier, { { _T("pier"), pierIdx } }, page };
}

InputLocation PGS::MakeLoadLocation(LPCTSTR part, LoadIDType loadID)
{
   return { part, { { _T("load"), loadID } } };
}

IndexType PGS::GetLocationID(const InputLocation& location, LPCTSTR name)
{
   const auto found = std::ranges::find(location.IDs, name, &WBFL::System::ContextField::Name);
   return found == location.IDs.end() ? INVALID_INDEX : static_cast<IndexType>(_tcstoull(found->Value.c_str(), nullptr, 10));
}

CSegmentKey PGS::GetSegmentKey(const InputLocation& location)
{
   return { GetLocationID(location, _T("group")), GetLocationID(location, _T("girder")), GetLocationID(location, _T("segment")) };
}

bool PGS::IsRelatedTo(const InputLocation& location, const CGirderKey& girderKey)
{
   if (location.Part != InputPart::Girder && location.Part != InputPart::ClosureJoint) return true;

   const auto key = GetSegmentKey(location);
   const auto matches = [](auto a, auto b) { return a == INVALID_INDEX || b == INVALID_INDEX || a == b; };
   return matches(key.groupIndex, girderKey.groupIndex) && matches(key.girderIndex, girderKey.girderIndex);
}

StatusEntry PGS::CreateStatus(Severity severity, LPCTSTR rule, LPCTSTR message, std::optional<InputLocation> location)
{
   StatusEntry entry;
   entry.Finding.Severity = severity;
   entry.Finding.Rule = rule;
   entry.Finding.Message = message;
   entry.Location = std::move(location);
   return entry;
}

StatusEntry PGS::CreateLoadStatus(const std::weak_ptr<Broker>& pWeakBroker, LPCTSTR part, LoadIDType loadID, LPCTSTR rule, LPCTSTR message)
{
   // Information, because the bridge can be analyzed without the load
   auto entry = CreateStatus(Severity::Info, rule, message, MakeLoadLocation(part, loadID));
   entry.Resolutions.push_back({ _T("DeleteLoad"), _T("Delete the load"), _T("The load is removed from the project. To correct the load instead, use Go to input."), {},
      [pWeakBroker, part = std::_tstring(part), loadID](const ResolutionValues&)
      {
         auto pBroker = pWeakBroker.lock();
         PRECONDITION_NOT_NULL(pBroker); // the project is closed, so nobody can choose a resolution
         DeleteLoad(pBroker, part, loadID);
      } });
   return entry;
}
