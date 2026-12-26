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

#include <System\Logger.h>
#include <exception>
#include <functional>
#include <mutex>
#include <optional>
#include <string>

namespace PGS
{
   /// Gives a log category a level while this object exists, then puts the level back as it was
   class CategoryLevelScope
   {
   public:
      CategoryLevelScope(std::_tstring category, WBFL::System::LogSeverity level) :
         m_Category(std::move(category)), m_PreviousLevel(WBFL::System::Logger::GetCategoryLevel(m_Category))
      {
         WBFL::System::Logger::SetCategoryLevel(m_Category, level);
      }

      ~CategoryLevelScope()
      {
         // GetCategoryLevel gives the level of a parent category if the category doesn't have one of its own
         WBFL::System::Logger::ClearCategoryLevel(m_Category);
         if (m_PreviousLevel.has_value() && WBFL::System::Logger::GetCategoryLevel(m_Category) != m_PreviousLevel)
         {
            WBFL::System::Logger::SetCategoryLevel(m_Category, *m_PreviousLevel);
         }
      }

      CategoryLevelScope(const CategoryLevelScope&) = delete;
      CategoryLevelScope& operator=(const CategoryLevelScope&) = delete;

   private:
      std::_tstring m_Category;
      std::optional<WBFL::System::LogSeverity> m_PreviousLevel;
   };

   /// Records how a section solver came to fail.
   ///
   /// The analyses are deterministic, so solving the same problem again fails in the same way. That is done with the solver's
   /// detailed records (its iterations) going to the log. There isn't anything to turn on, and there isn't a cost when
   /// the analysis works. The number of times this is done is limited, so a model that fails everywhere doesn't fill the log.
   class SolverFailureLog
   {
   public:
      /// The category of the solver's detailed records. The records of every slice (WBFL.RCSection.Slices) are left out, there are thousands
      static constexpr const TCHAR* SolverCategory = _T("WBFL.RCSection");
      static constexpr const TCHAR* SliceCategory = _T("WBFL.RCSection.Slices");

      /// @param maxDetails number of failures that are solved again
      explicit SolverFailureLog(IndexType maxDetails) : m_MaxDetails(maxDetails)
      {
      }

      /// Solves a failed problem again and logs the details
      /// @param category category of the records that introduce the details
      /// @param description the analysis and its location
      /// @param solveAgain solves the problem that failed. It is expected to throw, the exception is ignored here
      /// @return true if the problem was solved again, false if the limit was reached before
      bool LogDetails(const std::_tstring& category, const std::_tstring& description, const std::function<void()>& solveAgain)
      {
         std::lock_guard<std::mutex> lock(m_Mutex);
         if (m_MaxDetails <= m_nDetails)
         {
            if (!m_bLimitLogged)
            {
               m_bLimitLogged = true;
               WBFL_LOG(category, Info, _T("The details of the first {} failed solutions are in the log. The details of the others aren't logged."), m_MaxDetails);
            }
            return false;
         }
         m_nDetails++;

         WBFL_LOG(category, Info, _T("Begin: details of the failed solution, {}"), description);
         {
            const auto sliceLevel = WBFL::System::Logger::GetCategoryLevel(SliceCategory);
            CategoryLevelScope slices(SliceCategory, sliceLevel == WBFL::System::LogSeverity::Trace ? WBFL::System::LogSeverity::Trace : WBFL::System::LogSeverity::Info);
            CategoryLevelScope solver(SolverCategory, WBFL::System::LogSeverity::Trace);

            try
            {
               solveAgain();
            }
            catch (const std::exception&)
            {
               // conformance: this is the failure that the caller is reporting
            }
         }
         WBFL_LOG(category, Info, _T("End: details of the failed solution"));
         WBFL::System::Logger::Flush(); // the details are in the file even if the program doesn't end normally
         return true;
      }

   private:
      const IndexType m_MaxDetails;
      IndexType m_nDetails = 0;
      bool m_bLimitLogged = false;
      std::mutex m_Mutex;
   };
}
