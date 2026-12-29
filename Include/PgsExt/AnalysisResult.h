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

#include <PsgLib\PGSExceptions.h>
#include <FEA2D\XFEA2D.h>

class CAnalysisResult
{
public:
   CAnalysisResult(LPCTSTR lpszFile,long line) : m_File(lpszFile),m_Line(line),m_Result(S_OK){};
   CAnalysisResult(LPCTSTR lpszFile,long line,HRESULT hr) : m_File(lpszFile),m_Line(line),m_Result(hr) {ProcessHResult();}

   HRESULT operator=(HRESULT hr) { m_Result = hr; return ProcessHResult(); }

   operator HRESULT() { return m_Result; }

private:
   HRESULT ProcessHResult()
   {
      if ( FAILED(m_Result) )
      {
         ATLASSERT(false); // attention grabber
         // the file, the line and the error code are for the log, not for the user
         PGS::Throw<PGS::XUnwind>(PGS::XUnwind::Reason::AnalysisFailed, _T("An error occurred during the girder structural analysis"), m_File.GetString(), m_Line, { {_T("hr"), (Int32)m_Result} });
      }
      return m_Result;
   }
   HRESULT m_Result;
   CString m_File;
   long m_Line;
};

// WBFL::FEA2D::XFEA2D (like every WBFL::System::XBase) only signals that
// the library couldn't complete the operation - it carries no notion of
// severity. It's the client's job to decide whether that's fatal or not,
// and a girder structural analysis failure has always been treated as
// non-fatal here (the app reports the error and keeps running), the same
// way as a failed Fem2d COM call in CAnalysisResult above.
//
// Wrap any single FEA2D call (Model::ComputeXxx, etc.) in this macro to
// catch WBFL::FEA2D::XFEA2D and throw a PGS::XUnwind, stamped with
// *this* call site's file/line - XFEA2D's own file/line point inside
// FEA2D's implementation (wherever THROW_FEA2D fired), which isn't useful
// for knowing which of the many PGSuper call sites was responsible. It isn't lost:
// the caught exception becomes the cause, and the log has both.
#define FEA2D_ANALYSIS_RESULT(expr) \
   try \
   { \
      expr; \
   } \
   catch (const WBFL::FEA2D::XFEA2D& fea2d_ex) \
   { \
      PGS_THROW_UNWIND(AnalysisFailed, _T("An error occurred during the girder structural analysis\n") + fea2d_ex.GetReasonText()); \
   }