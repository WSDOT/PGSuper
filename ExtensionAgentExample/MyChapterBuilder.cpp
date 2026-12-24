///////////////////////////////////////////////////////////////////////
// ExtensionAgentExample - Extension Agent Example Project for PGSuper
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
#include "MyChapterBuilder.h"
#include "MyReportSpecification.h"

using namespace WBFL::Reporter;


CMyChapterBuilder::CMyChapterBuilder(bool bSelect) :
CPGSuperChapterBuilder(bSelect)
{
}

LPCTSTR CMyChapterBuilder::GetName() const
{
   return TEXT("Example Chapter");
}

Chapter* CMyChapterBuilder::Build(const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec,Uint16 level) const
{
   Chapter* pChapter = CPGSuperChapterBuilder::Build(pRptSpec,level);

   auto pSpec = std::dynamic_pointer_cast<const CMyReportSpecification>(pRptSpec);

   Paragraph* p = new Paragraph;
   *pChapter << p;

   *p << pSpec->GetMessage() << rptNewLine;

   return pChapter;
}
