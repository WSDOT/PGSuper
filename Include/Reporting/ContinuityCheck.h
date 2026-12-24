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

#ifndef INCLUDED_CONTINUITYCHECK_H_
#define INCLUDED_CONTINUITYCHECK_H_

#include <Reporting\ReportingExp.h>

class IEAFDisplayUnits;

/*****************************************************************************
CLASS 
   CContinuityCheck

   Encapsulates the construction of the continuity check report content.


DESCRIPTION
   Encapsulates the construction of the continuity check report content.

LOG
   rab : 09.14.2006 : Created file
*****************************************************************************/

class REPORTINGCLASS CContinuityCheck
{
public:
   // GROUP: LIFECYCLE

   //------------------------------------------------------------------------
   // Default constructor
   CContinuityCheck();

   //------------------------------------------------------------------------
   // Copy constructor
   CContinuityCheck(const CContinuityCheck& rOther);

   //------------------------------------------------------------------------
   // Destructor
   virtual ~CContinuityCheck();

   // GROUP: OPERATORS
   //------------------------------------------------------------------------
   // Assignment operator
   CContinuityCheck& operator = (const CContinuityCheck& rOther);

   // GROUP: OPERATIONS

   //------------------------------------------------------------------------
   // Builds the strand eccentricity table.
   virtual void Build(WBFL::Reporter::Chapter* pChapter,
                      std::shared_ptr<WBFL::EAF::Broker> pBroker,const CGirderKey& girderKey,
                      std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   // GROUP: ACCESS
   // GROUP: INQUIRY

protected:
   // GROUP: DATA MEMBERS
   // GROUP: LIFECYCLE
   // GROUP: OPERATORS
   // GROUP: OPERATIONS
   //------------------------------------------------------------------------
   void MakeCopy(const CContinuityCheck& rOther);

   //------------------------------------------------------------------------
   void MakeAssignment(const CContinuityCheck& rOther);

   // GROUP: ACCESS
   // GROUP: INQUIRY

private:
   // GROUP: DATA MEMBERS
   // GROUP: LIFECYCLE
   // GROUP: OPERATORS
   // GROUP: OPERATIONS
   // GROUP: ACCESS
   // GROUP: INQUIRY
};

// INLINE METHODS
//

// EXTERNAL REFERENCES
//

#endif // INCLUDED_CONTINUITYCHECK_H_
