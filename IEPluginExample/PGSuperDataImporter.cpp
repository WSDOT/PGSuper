///////////////////////////////////////////////////////////////////////
// IEPluginExample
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

// PGSuperDataImporter.cpp : Implementation of CPGSuperDataImporter
#include "stdafx.h"
#include "PGSuperDataImporter.h"

#include "PGSuperInterfaces.h"

#include <EAF/AutoProgress.h>


STDMETHODIMP CPGSuperDataImporter::Init(UINT nCmdID)
{
   return S_OK;
}

CString CPGSuperDataImporter::GetMenuText() const
{
   return CString("Project Data from External Data Source into this PGSuper project");
}

HBITMAP CPGSuperDataImporter::GetBitmapHandle() const
{
   return nullptr;
}

CString CPGSuperDataImporter::GetCommandHintText() const
{
   return CString("Status line hint text\nTool tip text");
}

HRESULT CPGSuperDataImporter::Import(std::shared_ptr<WBFL::EAF::Broker> pBroker)
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   int st = AfxMessageBox(_T("Simulate importing data from an external source by changing the alignment. Click Yes to do it!"), MB_YESNO);

   if (st == IDYES)
   {
      CompoundCurveData hcData;
      hcData.PIStation = 15.;
      hcData.FwdTangent = 2.25;
      hcData.Radius = 600;
      hcData.bFwdTangent = true;
      hcData.EntrySpiral = 0;
      hcData.ExitSpiral = 0;

      AlignmentData2 alignmentData;

      alignmentData.CompoundCurves.push_back(hcData);
      alignmentData.Direction = 2;
      alignmentData.RefStation = 150.0;
      alignmentData.xRefPoint = 50;
      alignmentData.yRefPoint = 50;

      // An edit makes all changes of an import one step in the Undo list, and puts everything back if something fails.
      // Each function that changes the project is an edit of its own, so this isn't needed for one change.
      GET_IFACE2(pBroker, IProjectEdit, pProjectEdit);
      auto edit = pProjectEdit->Edit(_T("Import alignment"));

      GET_IFACE2(pBroker, IRoadwayData, pRoadway);
      pRoadway->SetAlignmentData2(alignmentData);

      edit.Commit();

      return S_OK;
   }
   else
   {
      return E_FAIL;
   }
}
