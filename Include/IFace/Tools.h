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

#include <AgentTools.h>
#include <string>

#define VALIDATE_AND_CHECK_TO_LEVEL(lvl,bfn,cfn) \
if ( level >= lvl && m_Level < lvl ) \
{ \
   if ( !##bfn() ) \
      return lvl-1; \
\
   m_Level = lvl; \
\
   cfn(); \
}

#define VALIDATE_TO_LEVEL(lvl,fn) \
if ( level >= lvl && m_Level < lvl ) \
{ \
   if ( !##fn() ) \
      return lvl-1; \
\
   m_Level = lvl; \
}

#define VALIDATE_TO_LEVEL_EX(lvl,fn,progress) \
if ( level >= lvl && m_Level < lvl ) \
{ \
   if ( !##fn((progress)) ) \
      return lvl-1; \
\
   m_Level = lvl; \
}
