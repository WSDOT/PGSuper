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
#include <Reporting\PGSuperChapterBuilder.h>

#include <Reporting\SpanGirderReportSpecification.h>

using namespace WBFL::Reporter;


/****************************************************************************
CLASS
   CPGSuperChapterBuilder
****************************************************************************/
CPGSuperChapterBuilder::CPGSuperChapterBuilder(bool bSelect)
{
   m_bSelect = bSelect;
}

Uint16 CPGSuperChapterBuilder::GetMaxLevel() const
{
   return 1;
}

Chapter* CPGSuperChapterBuilder::Build(const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec,Uint16 level) const
{
   ASSERT( level <= GetMaxLevel() );

   Chapter* pChapter = new Chapter(GetName());
   Heading* pHeading = StyleManager::CreateChapterHeading();
   *pChapter << pHeading;
   *pHeading << GetName() << rptNewLine;
   return pChapter;
}

bool CPGSuperChapterBuilder::Select() const
{
   return m_bSelect;
}

void CPGSuperChapterBuilder::SetSelect(bool bSelect)
{
   m_bSelect = bSelect;
}

bool CPGSuperChapterBuilder::NeedsUpdate(const std::shared_ptr<const WBFL::ReportMgr::ReportHint>& pHint,const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec,Uint16 level) const
{
   int result = CGirderReportHint::IsMyGirder(pHint,pRptSpec);
   if ( 0 < result ) // this is a SegmentReportHint and it is for our segment
      return true;

   if ( result == 0 )
      return false;// this is a SegmentReportHint and it is not for our segment

   result = CSpanReportHint::IsMySpan(pHint,pRptSpec);
   if ( 0 < result )
      return true;

   if ( result == 0 )
      return false;

   result = CGirderLineReportHint::IsMyGirder(pHint,pRptSpec);
   if ( 0 < result )
      return true;

   if ( result == 0 )
      return false;

   // base class always returns true
   return WBFL::ReportMgr::ChapterBuilder::NeedsUpdate(pHint,pRptSpec,level);
}
