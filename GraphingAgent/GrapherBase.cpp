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
#include <IFace\Tools.h>
#include "GrapherBase.h"

// Interfaces
#include <EAF/EAFGraphManager.h>
#include <IFace\Project.h>

// Graph Builders
#include <Graphs\AnalysisResultsGraphBuilder.h>
#include <Graphs\SegmentAnalysisResultsGraphBuilder.h>
#include <Graphs\EffectivePrestressGraphBuilder.h>
#include <Graphs\FinishedElevationGraphBuilder.h>
#include <Graphs\StabilityGraphBuilder.h>
#include <Graphs\StressHistoryGraphBuilder.h>
#include <Graphs\GirderPropertiesGraphBuilder.h>
#include <Graphs\ConcretePropertyGraphBuilder.h>
#include <Graphs\DeflectionHistoryGraphBuilder.h>


bool CGrapherBase::InitCommonGraphBuilders(std::shared_ptr<WBFL::EAF::Broker> broker)
{
   GET_IFACE2(broker,IEAFGraphManager,pGraphMgr);

   pGraphMgr->SortByName(false); // don't sort alphabetically

   // add the graphs to the graph manager in near alphabetical order
   VERIFY(pGraphMgr->AddGraphBuilder(std::move(std::make_unique<CSegmentAnalysisResultsGraphBuilder>()))); // Analysis Results - Before Erection
   VERIFY(pGraphMgr->AddGraphBuilder(std::move(std::make_unique<CAnalysisResultsGraphBuilder>()))); // Analysis Results - After Erection
   VERIFY(pGraphMgr->AddGraphBuilder(std::move(std::make_unique<CConcretePropertyGraphBuilder>())));
   VERIFY(pGraphMgr->AddGraphBuilder(std::move(std::make_unique<CDeflectionHistoryGraphBuilder>())));
   VERIFY(pGraphMgr->AddGraphBuilder(std::move(std::make_unique<CFinishedElevationGraphBuilder>())));
   VERIFY(pGraphMgr->AddGraphBuilder(std::move(std::make_unique<CEffectivePrestressGraphBuilder>())));
   VERIFY(pGraphMgr->AddGraphBuilder(std::move(std::make_unique<CGirderPropertiesGraphBuilder>())));
   VERIFY(pGraphMgr->AddGraphBuilder(std::move(std::make_unique<CStabilityGraphBuilder>())));
   VERIFY(pGraphMgr->AddGraphBuilder(std::move(std::make_unique<CStressHistoryGraphBuilder>())));

   return true;
}
