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

// AgeAdjustedMaterial.h : Declaration of the CAgeAdjustedMaterial

#pragma once

#include <Beams/BeamsExp.h>
#include <IFace/BeamFactory.h>
#include <GenericBridgeModel/VaryingSegments.h>
#include <GenericBridgeModel/SplicedGirderSegment.h>

// The parts of creating a segment that are the same for several beam factories

namespace PGS
{
   namespace Beams
   {
      /// @brief The dimensions of the girder of a segment, from the girder library
      BEAMSFUNC const BeamFactory::Dimensions& GetGirderDimensions(const BeamFactory::SegmentDescription& description);

      /// @brief The length of the segment itself
      BEAMSFUNC const WBFL::GenericBridge::SegmentLayout& GetSegmentLayout(const BeamFactory::SegmentDescription& description);

      /// @brief Where the girder of the segment is in its group. Girders at the edge of the bridge don't have a shear key on the outside.
      BEAMSFUNC bool IsLeftExterior(const BeamFactory::SegmentDescription& description);
      BEAMSFUNC bool IsRightExterior(const BeamFactory::SegmentDescription& description);

      /// @brief A segment with the same section from end to end
      BEAMSFUNC std::unique_ptr<WBFL::GenericBridge::GirderSegment> CreatePrismaticSegment(const BeamFactory& factory, std::shared_ptr<WBFL::EAF::Broker> pBroker, const BeamFactory::SegmentDescription& description);

      /// @brief A segment of a spliced girder, with its depth variation, end blocks and web thickening
      BEAMSFUNC std::unique_ptr<WBFL::GenericBridge::GirderSegment> CreateSplicedSegment(const BeamFactory& factory, std::shared_ptr<WBFL::EAF::Broker> pBroker, const BeamFactory::SegmentDescription& description);

      /// @brief The depths along a girder, from the input of all of its segments
      BEAMSFUNC std::shared_ptr<const WBFL::GenericBridge::SplicedGirderProfile> CreateGirderProfile(const BeamFactory::SegmentDescription& description);

      /// @name Height and bottom flange depth of a segment of a spliced girder, from its input
      /// @{
      BEAMSFUNC Float64 GetSegmentHeight(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData& segment, Float64 Xs);
      BEAMSFUNC Float64 GetSegmentBottomFlangeDepth(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData& segment, Float64 Xs);
      /// @}

      /// @brief Changes the depths of a section
      /// @param section the section
      /// @param overallHeight height of the girder
      /// @param bottomFlangeDepth depth of the bottom flange, or -1 to keep it
      BEAMSFUNC void SetSectionDepths(WBFL::GenericBridge::VariableDepthSection& section, Float64 overallHeight, Float64 bottomFlangeDepth);
   }
}
