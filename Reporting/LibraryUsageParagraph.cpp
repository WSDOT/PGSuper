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
#include <System\DateTime.h>
#include <Reporting\LibraryUsageParagraph.h>
#include <Reporting\LibraryUsageTable.h>

#include <IFace/Tools.h>
#include <IFace\Project.h>

using namespace WBFL::Reporter;


/****************************************************************************
CLASS
   CLibraryUsageParagraph
****************************************************************************/

CLibraryUsageParagraph::CLibraryUsageParagraph()
{
}

CLibraryUsageParagraph::~CLibraryUsageParagraph()
{
}

Paragraph* CLibraryUsageParagraph::Build(std::shared_ptr<WBFL::EAF::Broker> pBroker, bool doPrintTable) const
{
   Paragraph* pParagraph = new Paragraph;

   GET_IFACE2(pBroker,ILibrary,pLibrary);
   std::chrono::system_clock::time_point time;
   
   std::_tstring strServer;
   std::_tstring strConfiguration;
   std::_tstring strMasterLibFile;
   pLibrary->GetMasterLibraryInfo(strServer,strConfiguration,strMasterLibFile,time);

   *pParagraph << _T("Configuration Server: ") << strServer << rptNewLine;
   *pParagraph << _T("Configuration Name: ") << strConfiguration << rptNewLine;
   *pParagraph << _T("Configuration Source: ") << strMasterLibFile << rptNewLine;
   *pParagraph << _T("Configuration Date Stamp: ") << WBFL::System::FormatDateTime(time) << rptNewLine;

   if (doPrintTable)
   {
      Table* table = CLibraryUsageTable().Build(pBroker);
      *pParagraph << table << rptNewLine;
   }

   return pParagraph;
}
