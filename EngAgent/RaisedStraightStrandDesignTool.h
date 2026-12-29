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

#include <IFace/Tools.h>
#include "DesignLog.h"
#include <IFace\Artifact.h>
#include <PgsExt\PoiMgr.h>

#include <PgsExt\GirderDesignArtifact.h>
#include <PsgLib\GirderData.h>
#include <PsgLib\GirderLibraryEntry.h>
#include "StrandResequencer.h"

#include <algorithm>
#include<list>
#include<vector>

/*****************************************************************************
CLASS 
   pgsRaisedStraightStrandDesignTool

   Encapsulates the strand design strategy for raised straight strands


DESCRIPTION

LOG
   rdp : 11.24.2014 : Created file 
*****************************************************************************/

class pgsRaisedStraightStrandDesignTool
{
public:
   pgsRaisedStraightStrandDesignTool(DESIGN_SHARED_LOGFILE lf, const GirderLibraryEntry* pGdrEntry);

   ~pgsRaisedStraightStrandDesignTool() = default;
   
   void Initialize(std::weak_ptr<WBFL::EAF::Broker> pBroker, StatusGroupIDType statusGroupID, pgsSegmentDesignArtifact* pArtif);

   // Add raised straight strands at the top of the adjustable group. This changes the 
   // minimum required number of strands as well
   // It also invalidates the current strand grid, so design loops are expected to restart after calling this
   bool AddRaisedStraightStrands();

   StrandIndexType GetMaxPermanentStrands();
   StrandIndexType GetNextNumPermanentStrands(StrandIndexType prevNum);
   StrandIndexType GetPreviousNumPermanentStrands(StrandIndexType nextNum); 
   bool IsValidNumPermanentStrands(StrandIndexType num);

   StrandIndexType GetNumUsedRaisedStrandLocations() const
   {
      return m_UsedRaisedStrandLocations;
   }

   StrandIndexType GetMinimumPermanentStrands() const;

   void ComputeNumStrands(StrandIndexType numPermStrands, StrandIndexType* pNStraightStrands, StrandIndexType* pNHarpedStrands) const;

   // return a config fill vector for given permanent strand type
   ConfigStrandFillVector CreateStrandFill(GirderLibraryEntry::psStrandType type, StrandIndexType numStrands) const; 

private:
   std::weak_ptr<WBFL::EAF::Broker> m_pBroker;
   inline std::shared_ptr<WBFL::EAF::Broker> GetBroker() const { return m_pBroker.lock(); }

   StatusGroupIDType m_StatusGroupID;
   const GirderLibraryEntry* m_pGdrEntry = nullptr;

   pgsSegmentDesignArtifact* m_pArtifact = nullptr;
   CSegmentKey m_SegmentKey;

   Float64 m_Yb;
   Float64 m_LowerKern;

   StrandIndexType m_MaxPermStrandCount;

   pgsStrandResequencer m_StrandResequencer;

   // possible raised strand locations
   struct RaisedStrandLocation
   {
      Float64                          m_Y;
      Float64                          m_X; // need X for sorting
      GridIndexType                    m_PermLibraryFillIdx;  // Permanent fill index in library
      GridIndexType                    m_LocalLibFillIdx; // Fill index in library for strand type
      StrandIndexType                  m_FillCount; 

      RaisedStrandLocation(Float64 X, Float64 Y, GridIndexType libraryFillIdx, GridIndexType localLibFillIdx, StrandIndexType fillCnt):
      m_X(X),m_Y(Y),m_PermLibraryFillIdx(libraryFillIdx), m_LocalLibFillIdx(localLibFillIdx), m_FillCount(fillCnt)
      {
      }

      bool operator==(const RaisedStrandLocation& rOther) const
      { 
         return ::IsEqual(m_Y,rOther.m_Y) && ::IsEqual(m_X,rOther.m_X);
      }

      bool operator<(const RaisedStrandLocation& rOther) const 
      { 
         if (m_Y < rOther.m_Y) 
            return true;
         else if (m_Y > rOther.m_Y) 
            return false;
         else
            return m_X < rOther.m_X; 
      }

   private:
      RaisedStrandLocation();
   };

   typedef std::set<RaisedStrandLocation> RaisedStrandCollection;
   typedef RaisedStrandCollection::iterator RaisedStrandIterator;
   typedef RaisedStrandCollection::reverse_iterator RaisedStrandReverseIterator;

   RaisedStrandCollection m_RaisedStrandPotentialLocations; // possible locations
   GridIndexType          m_UsedRaisedStrandLocations;      // number we have used

private:
	DECLARE_DESIGN_SHARED_LOGFILE;
};
