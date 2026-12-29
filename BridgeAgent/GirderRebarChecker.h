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

#include <GenericBridgeModel/SuperstructureMember.h>
#include <PGSuperTypes.h>
#include <functional>

class CLongitudinalRebarData;
class CSplicedGirderData;

/// @brief Looks for problems with the input of the longitudinal bars of a girder
class CGirderRebarChecker
{
public:
   /// @brief What the clear distance between bars depends on
   struct Concrete
   {
      pgsTypes::ConcreteType Type;
      Float64 MaxAggregateSize;
      Float64 FiberLength;
   };
   using GetConcrete = std::function<Concrete(const CSegmentKey& segmentKey)>;
   using GetLabel = std::function<std::_tstring(const CSegmentKey& segmentKey)>; ///< what a segment is called in the messages
   using ReportProblem = std::function<void(const CSegmentKey& segmentKey, const std::_tstring& message)>;

   /// @param girder the input
   /// @param member the girder in the bridge model
   /// Both must exist as long as this object.
   CGirderRebarChecker(const CSplicedGirderData& girder, const WBFL::GenericBridge::SuperstructureMember& member);

   void Check(const GetConcrete& getConcrete, const GetLabel& getLabel, const ReportProblem& report) const;

private:
   const CSplicedGirderData& m_Girder;
   const WBFL::GenericBridge::SuperstructureMember& m_Member;

   void CheckSpacing(const CSegmentKey& segmentKey, const Concrete& concrete, const GetLabel& getLabel, const ReportProblem& report) const;
   void CheckClosureJoint(const CSegmentKey& segmentKey, const ReportProblem& report) const;
};
