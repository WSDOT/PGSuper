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
#include "PGSuperApp.h"
#include "InplaceTemporarySupportStationEditEvents.h"
#include "EditTemporarySupportStation.h"

#include <IFace/Tools.h>
#include <IFace\Bridge.h>
#include <EAF\EAFDisplayUnits.h>
#include <IFace\Transactions.h>

#include <DManip/EditableStationTextBlock.h>

CInplaceTemporarySupportStationEditEvents::CInplaceTemporarySupportStationEditEvents(std::shared_ptr<WBFL::EAF::Broker> pBroker,SupportIndexType tsIdx) :
CInplaceEditDisplayObjectEvents(pBroker), m_TSIdx(tsIdx)
{
}

void CInplaceTemporarySupportStationEditEvents::Handle_OnChanged(std::shared_ptr<WBFL::DManip::iDisplayObject> pDO)
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   auto pTextBlock = std::dynamic_pointer_cast<WBFL::DManip::EditableStationTextBlock>(pDO);
   ATLASSERT(pTextBlock);

   Float64 old_station = pTextBlock->GetStation().GetValue();
   Float64 new_station = pTextBlock->GetEditedStation().GetValue();

   if (IsEqual(old_station, new_station))
      return;

   
   auto pBroker = EAFGetBroker();
   GET_IFACE2(pBroker, IBridge, pBridge);
   PierIndexType nPiers = pBridge->GetPierCount();
   Float64 startStation = pBridge->GetPierStation(0);
   Float64 endStation = pBridge->GetPierStation(nPiers - 1);
   if (new_station <= startStation || endStation <= new_station)
   {
      GET_IFACE2(pBroker, IEAFDisplayUnits, pDisplayUnits);
      CString strMsg;
      strMsg.Format(_T("Station %s is not on the bridge"), ::FormatStation(pDisplayUnits->GetStationFormat(), new_station));
      AfxMessageBox(strMsg, MB_OK | MB_ICONEXCLAMATION);
      return;
   }

   for (PierIndexType pierIdx = 0; pierIdx < nPiers; pierIdx++)
   {
      Float64 station = pBridge->GetPierStation(pierIdx);
      if (IsEqual(new_station, station))
      {
         GET_IFACE2(pBroker, IEAFDisplayUnits, pDisplayUnits);
         CString strMsg;
         strMsg.Format(_T("Cannot move temporary support to station %s. %s is at that location."), ::FormatStation(pDisplayUnits->GetStationFormat(), new_station),LABEL_PIER_EX(pBridge->IsAbutment(pierIdx),pierIdx));
         AfxMessageBox(strMsg, MB_OK | MB_ICONEXCLAMATION);
         return;
      }
   }

   SupportIndexType nTS = pBridge->GetTemporarySupportCount();
   for (SupportIndexType tsIdx = 0; tsIdx < nTS; tsIdx++)
   {
      Float64 station = pBridge->GetTemporarySupportStation(tsIdx);
      if (IsEqual(new_station, station))
      {
         GET_IFACE2(pBroker, IEAFDisplayUnits, pDisplayUnits);
         CString strMsg;
         strMsg.Format(_T("Cannot move temporary support to station %s. Temporary Support %d is at that location."), ::FormatStation(pDisplayUnits->GetStationFormat(), new_station), LABEL_TEMPORARY_SUPPORT(tsIdx));
         AfxMessageBox(strMsg, MB_OK | MB_ICONEXCLAMATION);
         return;
      }
   }

   std::unique_ptr<txnEditTemporarySupportStation> pTxn(std::make_unique<txnEditTemporarySupportStation>(m_TSIdx,old_station,new_station));
   GET_IFACE2(pBroker, IEAFTransactions, pTransactions);
   pTransactions->Execute(std::move(pTxn));
}
