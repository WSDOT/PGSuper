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

/// @brief Volume and surface areas of a segment, for its weight and for its volume to surface ratio
class CSegmentQuantities
{
public:
   /// @param member the girder. It must exist as long as this object.
   CSegmentQuantities(const WBFL::GenericBridge::SuperstructureMember& member, SegmentIndexType segIdx);

   /// @brief Volume of the concrete and the outside surface, with both ends
   ///
   /// The ducts of all tendons of the girder are taken out, except for U-beams. PGSuper has always used the volume of U-beams
   /// with the ducts in it. Taking them out changes the volume to surface ratio, and with it creep, shrinkage, and the stresses.
   WBFL::GenericBridge::GirderSegment::VolumeAndSurfaceArea GetVolumeAndSurfaceArea() const;

   /// @brief Surface area inside of the voids
   ///
   /// Two types of beams have an area that PGSuper has always calculated in its own way: the voids of box beams continue through the solid end blocks,
   /// and for decked slab beams the area of the void is used instead of its perimeter. WBFL::GenericBridge::GirderSegment::GetVoidSurfaceArea has the
   /// actual area. Changing to it changes the volume to surface ratio, and with it creep and shrinkage.
   Float64 GetVoidSurfaceArea() const;

private:
   const WBFL::GenericBridge::SuperstructureMember& m_Member;
   SegmentIndexType m_SegmentIdx;
};
