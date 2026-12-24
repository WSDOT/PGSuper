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

#include "StdAfx.h"
#include "TogaLongSectionChapterBuilder.h"

#include <Reporting\SpanGirderReportSpecification.h>

using namespace WBFL::Reporter;

CTogaLongSectionChapterBuilder::CTogaLongSectionChapterBuilder(bool bSelect) :
CPGSuperChapterBuilder(bSelect)
{
}

LPCTSTR CTogaLongSectionChapterBuilder::GetName() const
{
   return TEXT("Beginning of Long Section of Report");
}

Chapter* CTogaLongSectionChapterBuilder::Build(const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec,Uint16 level) const
{

   Chapter* pChapter = CPGSuperChapterBuilder::Build(pRptSpec,level);

   Paragraph* p = new Paragraph;

   *p <<italic(ON)<<bold(ON)<<_T("Note: Unless otherwise specified, all results output from this point on reflect values from the Precaster Optional Design.")<<bold(OFF)<<italic(OFF);

   *pChapter << p;

   return pChapter;
}
