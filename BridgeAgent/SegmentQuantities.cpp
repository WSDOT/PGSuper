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
#include "SegmentQuantities.h"
#include <GenericBridgeModel/BoxSections.h>
#include <GenericBridgeModel/UGirderSections.h>
#include <GeomModel/ShapeProperties.h>

CSegmentQuantities::CSegmentQuantities(const WBFL::GenericBridge::SuperstructureMember& member, SegmentIndexType segIdx) : m_Member(member), m_SegmentIdx(segIdx)
{
}

WBFL::GenericBridge::GirderSegment::VolumeAndSurfaceArea CSegmentQuantities::GetVolumeAndSurfaceArea() const
{
   const auto& segment = m_Member.GetSegment(m_SegmentIdx);
   const auto section = segment.CreateGirderSection(0.0, WBFL::GenericBridge::SectionBias::Right);
   if (dynamic_cast<const WBFL::GenericBridge::UGirderSection*>(section.get())) return segment.GetVolumeAndSurfaceArea(0.0);

   return m_Member.GetVolumeAndSurfaceArea(m_SegmentIdx);
}

Float64 CSegmentQuantities::GetVoidSurfaceArea() const
{
   const auto& segment = m_Member.GetSegment(m_SegmentIdx);
   const auto section = segment.CreateGirderSection(segment.GetLength() / 2, WBFL::GenericBridge::SectionBias::Right); // it isn't in an end block
   if (section->GetVoidCount() == 0) return 0.0;

   const auto shape = section->CreateVoidShape(0);
   if (dynamic_cast<const WBFL::GenericBridge::BoxBeamSection*>(section.get())) return shape->GetPerimeter() * segment.GetLength();

   const Float64 area = segment.GetVoidSurfaceArea();
   return dynamic_cast<const WBFL::GenericBridge::DeckedSlabBeamSection*>(section.get()) ? area * shape->GetProperties().GetArea() / shape->GetPerimeter() : area;
}
