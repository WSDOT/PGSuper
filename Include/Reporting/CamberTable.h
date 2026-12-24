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

#include <Reporting\ReportingExp.h>

class IEAFDisplayUnits;
struct CamberMultipliers;

/*****************************************************************************
CLASS 
   CCamberTable

   Encapsulates the construction of the camber table.


DESCRIPTION
   Encapsulates the construction of the camber table.

LOG
   rab : 11.29.1998 : Created file
*****************************************************************************/

class REPORTINGCLASS CCamberTable
{
public:
   CCamberTable();

   // Build the strand eccentricity tables
   void Build_Deck(std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey, 
                  bool bTempStrands, bool bSidewalk, bool bShearKey, bool bLongitudinalJoint, bool bConstruction, bool bOverlay, bool bDeckPanels,
                  std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, pgsTypes::CreepTime time, const CamberMultipliers& cm,
                  WBFL::Reporter::Table** pTable1,WBFL::Reporter::Table** pTable2,WBFL::Reporter::Table** pTable3) const;

   void Build_NoDeck(std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,
                     bool bTempStrands, bool bSidewalk, bool bShearKey, bool bLongitudinalJoint, bool bConstruction, bool bOverlay,
                     std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, pgsTypes::CreepTime time, const CamberMultipliers& cm,
                     WBFL::Reporter::Table** pTable1,WBFL::Reporter::Table** pTable2,WBFL::Reporter::Table** pTable3) const;

private:
   void GetPointsOfInterest(std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,PoiList* pvPoiRelease,PoiList* pvPoiStorage,PoiList* pvPoiErected) const;
   void Build_Deck_Y(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CSegmentKey& segmentKey,
      bool bTempStrands, bool bSidewalk, bool bShearKey, bool bLongitudinalJoint, bool bConstruction, bool bOverlay, bool bDeckPanels,
      std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, pgsTypes::CreepTime time, const CamberMultipliers& cm,
      WBFL::Reporter::Table** pTable1, WBFL::Reporter::Table** pTable2, WBFL::Reporter::Table** pTable3) const;

   void Build_Deck_XY(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CSegmentKey& segmentKey,
      bool bTempStrands, bool bSidewalk, bool bShearKey, bool bLongitudinalJoint, bool bConstruction, bool bOverlay, bool bDeckPanels,
      std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, pgsTypes::CreepTime time, const CamberMultipliers& cm,
      WBFL::Reporter::Table** pTable1, WBFL::Reporter::Table** pTable2, WBFL::Reporter::Table** pTable3) const;

   void Build_NoDeck_Y(std::shared_ptr<WBFL::EAF::Broker>pBroker, const CSegmentKey& segmentKey,
      bool bTempStrands, bool bSidewalk, bool bShearKey, bool bLongitudinalJoint, bool bConstruction, bool bOverlay,
      std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, pgsTypes::CreepTime time, const CamberMultipliers& cm,
      WBFL::Reporter::Table** pTable1, WBFL::Reporter::Table** pTable2, WBFL::Reporter::Table** pTable3) const;

   void Build_NoDeck_XY(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CSegmentKey& segmentKey,
      bool bTempStrands, bool bSidewalk, bool bShearKey, bool bLongitudinalJoint, bool bConstruction, bool bOverlay,
      std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, pgsTypes::CreepTime time, const CamberMultipliers& cm,
      WBFL::Reporter::Table** pTable1, WBFL::Reporter::Table** pTable2, WBFL::Reporter::Table** pTable3) const;
};
