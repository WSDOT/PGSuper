// The events. EventSinkManager::Fire calls every receiver, also when one of them fails, which is an error in the program: a receiver only
// discards its results or marks them out of date, and calculates later, when somebody asks. If a receiver fails, nobody knows which of
// its results are old, so Fire ends with XShutDown: the user can save, and the program closes.
// The receivers don't implement IInvalidateAll. It would call the function that has just failed.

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


//////////////////////////////////////////////////////////////////////////////
// CProxyIReporterEventSink
template <class T>
class CProxyIReporterEventSink : public WBFL::EAF::EventSinkManager<IReporterEventSink>
{
//IReporterEventSink : IUnknown
public:
	void Fire_ReportsChanged()
	{
      this->Fire(_T("OnReportsChanged"), &IReporterEventSink::OnReportsChanged);
	}
};
