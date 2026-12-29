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

#include <EAF/Broker.h>
#include "BridgeHelpers.h"
#include <GenericBridgeModel/EffectiveFlangeWidth.h>
#include <GenericBridgeModel/GirderSectionModel.h>
#include <EAF/EAFTypes.h>
#include <PgsExt/PoiKey.h>
#include <map>
#include <optional>
#include <set>

namespace WBFL::Reporter { class Chapter; class Table; }
class IEAFDisplayUnits;
class CBridgeDescription2;
namespace PGS::Beams { class BeamFactory; }

/// @brief The width of the deck that works together with a girder, by the rules of LRFD 4.6.2.6.1 and the project criteria
///
/// Widths are stored once they are calculated.
class CFlangeWidthCalculator : public WBFL::GenericBridgeTools::FlangeWidthRule
{
public:
   struct TributaryWidth
   {
      Float64 Left{ 0.0 };
      Float64 Right{ 0.0 };
      Float64 GetWidth() const { return Left + Right; }
   };

   struct Details
   {
      const WBFL::GenericBridgeTools::EffectiveFlangeWidth* Limits{ nullptr }; ///< for specifications before the 2008 interim provisions
      TributaryWidth Tributary;
      Float64 DeckOverhang{ 0.0 };
      bool bContinuousBarrier{ false };
      Float64 Ab{ 0.0 }; ///< area of the barrier
      Float64 ts{ 0.0 }; ///< thickness of the slab
      Float64 Width{ 0.0 }; ///< the effective flange width
   };

   CFlangeWidthCalculator(std::weak_ptr<WBFL::EAF::Broker> pBroker, StatusGroupIDType statusGroupID);

   /// @param bUseTribWidth true if the effective width is the tributary width for all specifications
   void SetUseTributaryWidth(bool bUseTribWidth);
   bool UseTributaryWidth() const;

   TributaryWidth GetTributaryWidths(const WBFL::GenericBridge::Bridge& bridge, GirderIDType gdrID, SegmentIndexType segIdx, Float64 Xs) const;
   Details GetDetails(const WBFL::GenericBridge::Bridge& bridge, GirderIDType gdrID, SegmentIndexType segIdx, Float64 Xs) const;

   void ReportEffectiveFlangeWidth(const WBFL::GenericBridge::Bridge& bridge,const CGirderKey& girderKey,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;

   Float64 GetEffectiveWidth(const WBFL::GenericBridge::Bridge& bridge, GirderIDType memberID, const Location& location) const override;
   Float64 GetTributaryWidth(const WBFL::GenericBridge::Bridge& bridge, GirderIDType memberID, const Location& location) const override;

private:
   std::weak_ptr<WBFL::EAF::Broker> m_pBroker; // weak: the agent that has this object is one of the broker's
   StatusGroupIDType m_StatusGroupID;
   StatusCallbackIDType m_scidInformationalWarning;
   StatusCallbackIDType m_scidBridgeDescriptionError;
   StatusCallbackIDType m_scidEffectiveFlangeWidthWarning;
   StatusCallbackIDType m_scidEffectiveFlangeWidthInfo;
   bool m_bUseTribWidth{ false };

   // these take a while to calculate and are needed often
   mutable bool m_bMaxSkewAngleComputed{ false };
   mutable Float64 m_MaxSkewAngle{ 0.0 };
   mutable std::set<CSegmentKey> m_LsChecks; // segments with a span to spacing ratio that is ok
   mutable std::map<SSMbrIntervalKey, TributaryWidth> m_TFW;
   mutable std::map<SSMbrIntervalKey, WBFL::GenericBridgeTools::EffectiveFlangeWidth> m_Limits;

   std::shared_ptr<PGS::Beams::BeamFactory> GetBeamFactory(const CSegmentKey& segmentKey) const;
   bool DoUseTributaryWidth(const CBridgeDescription2* pBridgeDesc) const;
   const WBFL::GenericBridgeTools::EffectiveFlangeWidth& GetLimits(const WBFL::GenericBridge::Bridge& bridge, GirderIDType gdrID, SegmentIndexType segIdx, Float64 Xs) const;

   void ReportEffectiveFlangeWidth_InteriorGirder(const WBFL::GenericBridge::Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportEffectiveFlangeWidth_InteriorGirder_Prismatic(const WBFL::GenericBridge::Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportEffectiveFlangeWidth_InteriorGirder_Nonprismatic(const WBFL::GenericBridge::Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportEffectiveFlangeWidth_InteriorGirderRow(const WBFL::GenericBridgeTools::EffectiveFlangeWidth* details,RowIndexType row,WBFL::Reporter::Table* table,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportEffectiveFlangeWidth_ExteriorGirder(const WBFL::GenericBridge::Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportEffectiveFlangeWidth_ExteriorGirder_SingleTopFlange(const WBFL::GenericBridge::Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportEffectiveFlangeWidth_ExteriorGirder_SingleTopFlange_Prismatic(const WBFL::GenericBridge::Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportEffectiveFlangeWidth_ExteriorGirder_SingleTopFlange_Nonprismatic(const WBFL::GenericBridge::Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportEffectiveFlangeWidth_ExteriorGirder_MultiTopFlange(const WBFL::GenericBridge::Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportEffectiveFlangeWidth_ExteriorGirder_MultiTopFlange_Prismatic(const WBFL::GenericBridge::Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportEffectiveFlangeWidth_ExteriorGirder_MultiTopFlange_Nonprismatic(const WBFL::GenericBridge::Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
};
