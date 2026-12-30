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

#include <EAF\Broker.h>
#include <IFace\DistributionFactors.h>

/// The work of IDistributionFactorInput. The agent only passes the calls on.
namespace PGS::DistributionFactorInput
{
   DistributionFactorTable GetAllRows(const std::shared_ptr<WBFL::EAF::Broker>& pBroker);
   DistributionFactorTable Calculate(const std::shared_ptr<WBFL::EAF::Broker>& pBroker, pgsTypes::DistributionFactorMethod method, WBFL::LRFD::RangeOfApplicabilityAction action, DistributionFactorTable rows);
   void Enter(const std::shared_ptr<WBFL::EAF::Broker>& pBroker, const DistributionFactorTable& factors);
   void SetMethod(const std::shared_ptr<WBFL::EAF::Broker>& pBroker, pgsTypes::DistributionFactorMethod method, WBFL::LRFD::RangeOfApplicabilityAction action);
}
