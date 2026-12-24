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


// Miscellaneous helper functions
#pragma once

#include <Beams\BeamsExp.h>

#include <IFace\BeamFamily.h>

#include <IFace\BeamFactory.h>

#include <EAF\EAFDisplayUnits.h>
#include <LRFD\LiveLoadDistributionFactorBase.h>

#include <PsgLib\PrecastSegmentData.h>
#include <PsgLib\SplicedGirderData.h>
#include <PsgLib\GirderGroupData.h>
#include <IFace\AgeAdjustedMaterial.h>

// String for interior girder override and macro to report it
#define LLDF_INTOVERRIDE_STR _T("Note: Using distribution factor for interior girder. Project Criteria set so exterior girder factor cannot be less than interior.")
#define REPORT_LLDF_INTOVERRIDE(p) if (p.ControllingMethod.IsSet(WBFL::LRFD::DFMethod::InteriorOverride)) { (*pPara) << rptNewLine << LLDF_INTOVERRIDE_STR << rptNewLine; }


class IBridge;
namespace WBFL::Reporter { class Paragraph; }
class pgsPoiMgr;

namespace PGS
{
   namespace Beams
   {
      void BEAMSFUNC ReportLeverRule(WBFL::Reporter::Paragraph* pPara,bool isMoment, Float64 specialFactor, WBFL::LRFD::ILiveLoadDistributionFactor::LeverRuleMethod& lrd,std::shared_ptr<WBFL::EAF::Broker> pBroker,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits);
      void BEAMSFUNC ReportRigidMethod(WBFL::Reporter::Paragraph* pPara,WBFL::LRFD::ILiveLoadDistributionFactor::RigidMethod& rd,std::shared_ptr<WBFL::EAF::Broker> pBroker,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits);
      void BEAMSFUNC ReportLanesBeamsMethod(WBFL::Reporter::Paragraph* pPara,WBFL::LRFD::ILiveLoadDistributionFactor::LanesBeamsMethod& rd,std::shared_ptr<WBFL::EAF::Broker> pBroker,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits);

      IndexType BEAMSFUNC GetBeamTypeCount();
      CLSID BEAMSFUNC GetBeamCLSID(IndexType idx);
      CATID BEAMSFUNC GetBeamCATID(IndexType idx);

      void BEAMSFUNC BuildAgeAdjustedGirderMaterialModel(std::shared_ptr<WBFL::EAF::Broker> pBroker,const CPrecastSegmentData* pSegment,ISuperstructureMemberSegment* segment,IAgeAdjustedMaterial** ppMaterial);
      void BEAMSFUNC BuildAgeAdjustedJointMaterialModel(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData* pSegment, ISuperstructureMemberSegment* segment, IAgeAdjustedMaterial** ppMaterial);

      void BEAMSFUNC MakeRectangle(Float64 width, Float64 depth, Float64 xOffset, Float64 yOffset,IShape** ppShape);

      bool BEAMSFUNC IsInEndBlock(Float64 Xs, pgsTypes::SectionBias sectionBias, Float64 leftEndBlockLength, Float64 rightEndBlockLength, Float64 Lg);
      bool BEAMSFUNC IsInEndBlock(Float64 Xs, pgsTypes::SectionBias sectionBias, Float64 endBlockLength, Float64 Lg);

      bool BEAMSFUNC IsSupportedDeckType(pgsTypes::SupportedDeckType deckType, const BeamFactory* pFactory, pgsTypes::SupportedBeamSpacing spacingType);

      void BEAMSFUNC LayoutIBeamEndBlockPointsOfInterest(const CSegmentKey& segmentKey, const CPrecastSegmentData* pSegment, Float64 segmentLength, pgsPoiMgr* pPoiMgr);

      // Pier location in segment coordinates (Xs) for web thickening. Returns -1 if no web thickening is present in the segment.
      Float64 BEAMSFUNC GetWebThickeningPierLocation(std::shared_ptr<IBridge> pBridge, const CSegmentKey& segmentKey, Float64 segmentLength);
      void BEAMSFUNC LayoutWebThickeningPointsOfInterest(std::shared_ptr<IBridge> pBridge, const CSegmentKey& segmentKey, const CPrecastSegmentData* pSegment, Float64 segmentLength, pgsPoiMgr* pPoiMgr);


      /// @brief Base implementation of BeamFamily - the recommended starting point for a new beam
      /// family. Handles discovering and creating member BeamFactory components for you; a
      /// concrete family only needs to override GetCLSID() (the family's own CLSID) and GetCATID()
      /// (the component category its member factories are registered under), then call Init() -
      /// see \ref creating_a_beam_type "Creating a Beam Type".
      class BEAMSCLASS BeamFamilyImpl :
         public BeamFamily
      {
      public:
         // IBeamFamily
         CString GetName() const override;
         void RefreshFactoryList() override;
         const std::vector<CString>& GetFactoryNames() const override;
         CLSID GetFactoryCLSID(LPCTSTR strName) const override;
         std::shared_ptr<BeamFactory> CreateFactory(LPCTSTR strName) const override;

      protected:
         /// @brief Call from a derived class's constructor once GetCLSID()/GetCATID() are ready to use
         void Init();

         /// @brief Returns this family's own CLSID
         virtual const CLSID& GetCLSID() const = 0;
         /// @brief Returns the component category this family's member BeamFactory objects are registered under
         virtual const CATID& GetCATID() const = 0;

         typedef std::map<CString, CLSID> FactoryContainer;
         FactoryContainer m_Factories;
         std::vector<CString> m_Names;
      };
   };
};
