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

#include <CoordGeom/BridgeFramingGeometry.h>
#include <GenericBridgeModel/Bridge.h>
#include <PGSuperTypes.h>

class CBridgeDescription2;

/// @brief Adds the boundary of the deck to the framing geometry of the bridge
///
/// If the bridge doesn't have a cast deck, the outside edges of the exterior girders are the edges of the deck.
class CDeckBoundaryBuilder
{
public:
   /// @param bridgeDesc the input. It must exist as long as this object.
   /// @param bridge the bridge model with its girders. It must exist as long as this object.
   CDeckBoundaryBuilder(const CBridgeDescription2& bridgeDesc, const WBFL::GenericBridge::Bridge& bridge);

   /// @param geometry the framing geometry of the bridge model
   void AddBoundary(WBFL::COGO::BridgeFramingGeometry& geometry) const;

private:
   const CBridgeDescription2& m_BridgeDesc;
   const WBFL::GenericBridge::Bridge& m_Bridge;

   void AddParallelEdges(WBFL::COGO::BridgeFramingGeometry& geometry) const;
   void AddEdges(WBFL::COGO::BridgeFramingGeometry& geometry, std::shared_ptr<WBFL::COGO::Path> left, std::shared_ptr<WBFL::COGO::Path> right) const;
   void AddGirderEdge(WBFL::COGO::BridgeFramingGeometry& geometry, const CSegmentKey& segmentKey, bool isLeft, WBFL::COGO::Path& path) const;
};
