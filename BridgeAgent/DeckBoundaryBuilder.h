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

   /// @param pGeometry the framing geometry of the bridge model
   /// @param pCogoEngine used for the edges that are described with points
   void AddBoundary(IBridgeGeometry* pGeometry, ICogoEngine* pCogoEngine) const;

private:
   const CBridgeDescription2& m_BridgeDesc;
   const WBFL::GenericBridge::Bridge& m_Bridge;

   void AddParallelEdges(IBridgeGeometry* pGeometry) const;
   void AddEdges(IBridgeGeometry* pGeometry, IPath* pLeft, IPath* pRight) const;
   void AddGirderEdge(IBridgeGeometry* pGeometry, ILocate2* pLocate, const CSegmentKey& segmentKey, bool isLeft, IPath* pPath) const;
};
