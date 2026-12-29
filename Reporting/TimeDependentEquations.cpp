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
#include "TimeDependentEquations.h"
#include <Reporter\Reporter.h>
#include <System\Checks.h>
#include <map>

WBFL::Reporter::Equation GetTimeDependentEquation(const std::_tstring& picture)
{
   // When you change the LaTeX, make the picture again, so all browsers show the same equation
   static const std::map<std::_tstring, std::_tstring> equations
   {
      // Creep factors of LRFD, the UHPC guide specification and PCI UHPC
      { _T("Creep_PCI_UHPC_PCTT.png"), _T(R"(\psi(t,t_i) = 0.3 K_1 K_2 k_s k_{hc} k_f k_{td} t_i^{-0.118})") },
      { _T("Creep_PCI_UHPC.png"), _T(R"(\psi(t,t_i) = 1.2 K_1 K_2 k_s k_{hc} k_f k_{td} t_i^{-0.118})") },
      { _T("PCI_UHPC_Factors.png"), _T(R"(\begin{aligned} k_s &= 1.0 \\ k_{hc} &= 1.0 \\ k_{hs} &= 1.0 \\ k_f &= 1.0 \\ k_{td} &= \dfrac{t}{12\left(\dfrac{100 - 4f^{\prime}_{ci}}{f^{\prime}_{ci} + 20}\right) + t} \end{aligned})") },
      { _T("Creep_UHPC.png"), _T(R"(\psi_b(t_f,t_i) = 1.2 K_1 K_2 k_s k_{hc} k_f k_{td} k_l)") },
      { _T("UHPC_Factors.png"), _T(R"(\begin{aligned} k_s &= 1.0 \\ k_{hc} &= 1.12 - 0.0024H \\ k_{hs} &= 1.5 - 0.01H \\ k_f &= \dfrac{18}{1.5f^{\prime}_{ci} - 3} \\ k_{td} &= \dfrac{t}{\left(\dfrac{300}{f^{\prime}_{ci} + 30}\right) + 0.8t^{0.98}} \\ k_l &= \begin{cases} 1.0 & \text{if } t_i < 7.0 \text{ days} \\ (t_i - 6)^{-0.15} \geq 0.5 & \text{if } t_i \geq 7.0 \text{ days} \end{cases} \end{aligned})") },
      { _T("LRFDCreepEqn.png"), _T(R"(\psi(t,t_i) = 3.5 k_c k_f\left(1.58 - \dfrac{H}{120}\right)t_i^{-0.118}\,\dfrac{(t - t_i)^{0.6}}{10.0 + (t - t_i)^{0.6}})") },
      { _T("KfEqn-SI.png"), _T(R"(k_f = \dfrac{62}{42 + f^{\prime}_c})") },
      { _T("KfEqn-US.png"), _T(R"(k_f = \dfrac{1}{0.67 + \left(\dfrac{f^{\prime}_c}{9}\right)})") },
      { _T("KcEqn-SI.png"), _T(R"(k_c = \left[\dfrac{\dfrac{t}{26e^{0.0142(V/S)} + t}}{\dfrac{t}{45 + t}}\right]\left[\dfrac{1.80 + 1.77e^{-0.0213(V/S)}}{2.587}\right])") },
      { _T("KcEqn-US.png"), _T(R"(k_c = \left[\dfrac{\dfrac{t}{26e^{0.36(V/S)} + t}}{\dfrac{t}{45 + t}}\right]\left[\dfrac{1.80 + 1.77e^{-0.54(V/S)}}{2.587}\right])") },
      { _T("LRFDCreepEqn2007.png"), _T(R"(\psi(t,t_i) = 1.9 K_1 K_2 k_s k_{hc} k_f k_{td} t_i^{-0.118})") },
      { _T("LRFDCreepEqn2005.png"), _T(R"(\psi(t,t_i) = 1.9 K_1 K_2 k_{vs} k_{hc} k_f k_{td} t_i^{-0.118})") },
      { _T("KvsEqn-SI.png"), _T(R"(k_{vs} = 1.45 - 0.0051\,(V/S) \geq 1.0)") },
      { _T("KvsEqn-US.png"), _T(R"(k_{vs} = 1.45 - 0.13\,(V/S) \geq 1.0)") },
      { _T("KvsEqn2006-SI.png"), _T(R"(k_{vs} = 1.45 - 0.0051\,(V/S) \geq 0.0)") },
      { _T("KvsEqn2006-US.png"), _T(R"(k_{vs} = 1.45 - 0.13\,(V/S) \geq 0.0)") },
      { _T("KvsEqn2007-SI.png"), _T(R"(k_s = 1.45 - 0.0051\,(V/S) \geq 1.0)") },
      { _T("KvsEqn2007-US.png"), _T(R"(k_s = 1.45 - 0.13\,(V/S) \geq 1.0)") },
      { _T("KhcEqn.png"), _T(R"(k_{hc} = 1.56 - 0.008H)") },
      { _T("KfEqn2005-SI.png"), _T(R"(k_f = \dfrac{35}{7 + f^{\prime}_{ci}})") },
      { _T("KfEqn2005-US.png"), _T(R"(k_f = \dfrac{5}{1 + f^{\prime}_{ci}})") },
      { _T("KtdEqn-SI.png"), _T(R"(k_{td} = \left(\dfrac{t}{61 - 0.58f^{\prime}_{ci} + t}\right))") },
      { _T("KtdEqn-US.png"), _T(R"(k_{td} = \left(\dfrac{t}{61 - 4f^{\prime}_{ci} + t}\right))") },
      { _T("KtdEqn-US2015.png"), _T(R"(k_{td} = \dfrac{t}{12\left(\dfrac{100 - 4f^{\prime}_{ci}}{f^{\prime}_{ci} + 20}\right) + t})") },

      // Time-step method. The code is in Beams/TimeStepLossEngineer.cpp
      { _T("TransformedProperties.png"), _T(R"(A_{tr} = \dfrac{\sum E_k A_k}{E_{tr}} \quad Y_{tr} = \dfrac{\sum E_k A_k Y_k}{E_{tr} A_{tr}} \quad I_{tr} = \dfrac{\sum E_k\left(I_k + A_k(Y_{tr} - Y_k)^2\right)}{E_{tr}})") },
      { _T("FreeCreep_Axial.png"), _T(R"(\Delta\varepsilon_c(i_e,i_b) = \sum_{j=1}^{i-1}\dfrac{\Delta P_c(j_m)}{A_c E_c(j_m)}\left[\chi(i_e)\psi(i_e,j_m) - \chi(i_b)\psi(i_b,j_m)\right])") },
      { _T("FreeCreep_Curvature.png"), _T(R"(\Delta\varphi_c(i_e,i_b) = \sum_{j=1}^{i-1}\dfrac{\Delta M_c(j_m)}{I_c E_c(j_m)}\left[\chi(i_e)\psi(i_e,j_m) - \chi(i_b)\psi(i_b,j_m)\right])") },
      { _T("ApparentRelaxationStrain.png"), _T(R"(\Delta\varepsilon_r = -\dfrac{\Delta f_r(i_e,i_b)}{E_{ps}})") },
      { _T("IncrementalRestrainingForce_Axial.png"), _T(R"((\Delta P_r)_k = -(\Delta\varepsilon)(E_k A_k))") },
      { _T("IncrementalRestrainingForce_Moment.png"), _T(R"((\Delta M_r)_k = -(\Delta\varphi)(E_k I_k))") },
      { _T("TotalRestrainingForce_Axial.png"), _T(R"(P_r = \sum_k (\Delta P_r)_k)") },
      { _T("TotalRestrainingForce_Moment.png"), _T(R"(M_r = \sum_k \left((\Delta M_r)_k + (\Delta P_r)_k(Y_{tr} - Y_k)\right))") },
      { _T("TotalRestrainingDeformation_Axial.png"), _T(R"(\varepsilon_r = \dfrac{P_r}{E_{tr} A_{tr}})") },
      { _T("TotalRestrainingDeformation_Curvature.png"), _T(R"(\varphi_r = \dfrac{M_r}{E_{tr} I_{tr}})") },
      { _T("RestrainedComponentForces_Axial.png"), _T(R"(\Delta P_k = \left[\dfrac{(\overline{P_r} - P_r)}{E_{tr} A_{tr}} + \dfrac{(\overline{M_r} - M_r)(Y_{tr} - Y_k)}{E_{tr} I_{tr}}\right]E_k A_k + (\Delta P_r)_k)") },
      { _T("RestrainedComponentForces_Moment.png"), _T(R"(\Delta M_k = (\overline{M_r} - M_r)\left(\dfrac{E_k I_k}{E_{tr} I_{tr}}\right) + (\Delta M_r)_k)") },
      { _T("IncrementalForce_Axial.png"), _T(R"(\Delta P_k = \left[\dfrac{\Delta P}{A_{tr} E_{tr}} + \dfrac{\Delta M(Y_{tr} - Y_k)}{I_{tr} E_{tr}}\right]A_k E_k)") },
      { _T("IncrementalForce_Moment.png"), _T(R"(\Delta M_k = \Delta M\dfrac{I_k E_k}{I_{tr} E_{tr}})") },
      { _T("IncrementalComponentStress.png"), _T(R"(\begin{array}{l} \text{Concrete elements below girder-slab interface} \\ \Delta f_k(\text{top}) = \dfrac{\Delta P_k}{A_k} + \dfrac{\Delta M_k Y_k}{I_k}, \quad \Delta f_k(\text{bottom}) = \dfrac{\Delta P_k}{A_k} + \dfrac{\Delta M_k(H_k + Y_k)}{I_k} \\ \text{Concrete elements above girder-slab interface} \\ \Delta f_k(\text{top}) = \dfrac{\Delta P_k}{A_k} + \dfrac{\Delta M_k(Y_k - H_k)}{I_k}, \quad \Delta f_k(\text{bottom}) = \dfrac{\Delta P_k}{A_k} + \dfrac{\Delta M_k Y_k}{I_k} \\ \text{Reinforcement (strands, tendons, rebar)} \\ \Delta f_k = \dfrac{\Delta P_k}{A_k} \end{array})") },
      { _T("IncrementalComponentStrain.png"), _T(R"(\begin{array}{l} \text{Concrete elements below girder-slab interface} \\ \varepsilon(\text{top}) = \dfrac{\Delta f_k(\text{top})}{E_c} + \Delta\varepsilon_{sh} + \Delta\varepsilon_{cr} + \Delta\varphi_{cr}Y_k \\ \varepsilon(\text{bot}) = \dfrac{\Delta f_k(\text{bot})}{E_c} + \Delta\varepsilon_{sh} + \Delta\varepsilon_{cr} + \Delta\varphi_{cr}(H_k + Y_k) \\ \text{Concrete elements above girder-slab interface} \\ \varepsilon(\text{top}) = \dfrac{\Delta f_k(\text{top})}{E_c} + \Delta\varepsilon_{sh} + \Delta\varepsilon_{cr} + \Delta\varphi_{cr}(Y_k - H_k) \\ \varepsilon(\text{bot}) = \dfrac{\Delta f_k(\text{bot})}{E_c} + \Delta\varepsilon_{sh} + \Delta\varepsilon_{cr} + \Delta\varphi_{cr}Y_k \end{array})") },

      // Creep, shrinkage and relaxation of the time-step method. The code is in WBFL (Materials, LRFD) and BridgeAgent (GetIncrementalRelaxationDetails)
      { _T("AASHTO_Creep_Before_2005.png"), _T(R"(\begin{aligned} \psi(t,t_i) &= 3.5 k_c k_f\left(1.58 - \dfrac{H}{120}\right)t_i^{-0.118}\,\dfrac{(t - t_i)^{0.6}}{10.0 + (t - t_i)^{0.6}} \\ k_c &= \left[\dfrac{\dfrac{(t - t_i)}{26e^{0.36(V/S)} + (t - t_i)}}{\dfrac{(t - t_i)}{45 + (t - t_i)}}\right]\left[\dfrac{1.80 + 1.77e^{-0.54(V/S)}}{2.587}\right] \\ k_f &= \dfrac{1}{0.67 + \left(\dfrac{f^{\prime}_c}{9}\right)} \end{aligned})") },
      { _T("AASHTO_Creep_2015.png"), _T(R"(\begin{aligned} \psi(t,t_i) &= 1.9 k_{vs} k_{hc} k_f k_{td} t_i^{-0.118} \\ k_{vs} &= 1.45 - 0.13\left(\dfrac{V}{S}\right) \geq 1.0 \\ k_{hc} &= 1.56 - 0.008H \\ k_f &= \dfrac{5}{1 + f^{\prime}_{ci}} \\ k_{td} &= \dfrac{t}{12\left(\dfrac{100 - 4f^{\prime}_{ci}}{f^{\prime}_{ci} + 20}\right) + t} \end{aligned})") },
      { _T("AASHTO_Creep_2005.png"), _T(R"(\begin{aligned} \psi(t,t_i) &= 1.9 k_{vs} k_{hc} k_f k_{td} t_i^{-0.118} \\ k_{vs} &= 1.45 - 0.13\left(\dfrac{V}{S}\right) \geq 1.0 \\ k_{hc} &= 1.56 - 0.008H \\ k_f &= \dfrac{5}{1 + f^{\prime}_{ci}} \\ k_{td} &= \left(\dfrac{t}{61 - 4f^{\prime}_{ci} + t}\right) \end{aligned})") },
      { _T("ACI209_Creep.png"), _T(R"(\begin{aligned} \psi(t,t_{la}) &= (\gamma_t \gamma_{la} \gamma_\lambda \gamma_{vs})\,2.35 \\ \gamma_t &= \dfrac{(t - t_{la})^{0.6}}{10 + (t - t_{la})^{0.6}} \\ \gamma_{la} &= 1.25t_{la}^{-0.118} \text{ for moist cured concrete with loading age after 7 days} \\ \gamma_{la} &= 1.13t_{la}^{-0.094} \text{ for steam cured concrete with loading age after 3 days} \\ \gamma_\lambda &= 1.27 - 0.0067(RH) \text{ for } 40\% < RH \\ \gamma_{vs} &= \dfrac{2}{3}\left(1 + 1.13e^{-0.54(V/S)}\right) \end{aligned})") },
      { _T("CEBFIP1990_Creep.png"), _T(R"(\begin{aligned} \psi(t,t_o) &= \psi_o \beta_c(t - t_o) \\ \psi_o &= \psi_{RH}\,\beta\left((f^{\prime}_c)_{28}\right)\beta(t_o) \\ \psi_{RH} &= 1 + \dfrac{1 - \dfrac{RH}{100\%}}{0.46\left(\dfrac{h}{3.937\text{ in}}\right)^{1/3}} \\ \beta\left((f^{\prime}_c)_{28}\right) &= \dfrac{5.3}{\left(\dfrac{(f^{\prime}_c)_{28}}{1.45}\right)^{0.5}} \\ \beta(t_o) &= \dfrac{1}{0.1 + (t_o)^{0.2}} \\ \beta_c(t - t_o) &= \left[\dfrac{(t - t_o)}{\beta_H + (t - t_o)}\right]^{0.3} \\ \beta_H &= 150\left\{1 + \left(1.2\dfrac{RH}{100\%}\right)^{18}\right\}\dfrac{h}{3.937\text{ in}} + 250 \leq 1500 \\ h &= 2\left(\dfrac{V}{S}\right) \end{aligned})") },
      { _T("AASHTO_Shrinkage_Before_2005.png"), _T(R"(\begin{aligned} \Delta\varepsilon_{sh} &= \varepsilon_{sh}(t_e) - \varepsilon_{sh}(t_b) \\ \varepsilon_{sh} &= -k_s k_h\left(\dfrac{t}{35.0 + t}\right)0.51 \times 10^{-3} \text{ (moist cured)} \\ \varepsilon_{sh} &= -k_s k_h\left(\dfrac{t}{55.0 + t}\right)0.56 \times 10^{-3} \text{ (steam cured)} \\ k_s &= \left[\dfrac{\dfrac{t}{26e^{0.36(V/S)} + t}}{\dfrac{t}{45 + t}}\right]\left[\dfrac{1064 - 94\left(\dfrac{V}{S}\right)}{923}\right] \\ k_h &= \dfrac{140 - H}{70}, \quad H < 80\% \\ k_h &= \dfrac{3(100 - H)}{70}, \quad H \geq 80\% \end{aligned})") },
      { _T("AASHTO_Shrinkage_2015.png"), _T(R"(\begin{aligned} \Delta\varepsilon_{sh} &= \varepsilon_{sh}(t_e) - \varepsilon_{sh}(t_b) \\ \varepsilon_{sh} &= -k_{vs} k_{hs} k_f k_{td} \, 0.48 \times 10^{-3} \\ k_{vs} &= 1.45 - 0.13\left(\dfrac{V}{S}\right) \geq 1.0 \\ k_{hs} &= (2.0 - 0.014H) \\ k_f &= \dfrac{5}{1 + f^{\prime}_{ci}} \\ k_{td} &= \dfrac{t}{12\left(\dfrac{100 - 4f^{\prime}_{ci}}{f^{\prime}_{ci} + 20}\right) + t} \end{aligned})") },
      { _T("AASHTO_Shrinkage_2005.png"), _T(R"(\begin{aligned} \Delta\varepsilon_{sh} &= \varepsilon_{sh}(t_e) - \varepsilon_{sh}(t_b) \\ \varepsilon_{sh} &= -k_{vs} k_{hs} k_f k_{td} \, 0.48 \times 10^{-3} \\ k_{vs} &= 1.45 - 0.13\left(\dfrac{V}{S}\right) \geq 1.0 \\ k_{hs} &= (2.0 - 0.014H) \\ k_f &= \dfrac{5}{1 + f^{\prime}_{ci}} \\ k_{td} &= \left(\dfrac{t}{61 - 4f^{\prime}_{ci} + t}\right) \end{aligned})") },
      { _T("ACI209_Shrinkage.png"), _T(R"(\begin{aligned} \Delta\varepsilon_{sh} &= \varepsilon_{sh}(t_e) - \varepsilon_{sh}(t_b) \\ \varepsilon_{sh} &= (\gamma_t \gamma_{cp} \gamma_\lambda \gamma_{vs})\,780 \times 10^{-6} \text{ where } \gamma_{cp} \gamma_\lambda \gamma_{vs} \geq 0.2 \\ \gamma_t &= \dfrac{t}{f + t} \\ \gamma_{cp} &= \text{constant from ACI 209R-92 Table 2.5.3} \\ \gamma_\lambda &= 1.0, \quad RH < 40\% \\ \gamma_\lambda &= 1.40 - 0.0102(RH), \quad 40\% \leq RH \leq 80\% \\ \gamma_\lambda &= 3.00 - 0.030(RH), \quad 80\% < RH \leq 100\% \\ \gamma_{vs} &= 1.2e^{-0.12(V/S)} \end{aligned})") },
      { _T("CEBFIP1990_Shrinkage.png"), _T(R"(\begin{aligned} \Delta\varepsilon_{sh} &= \varepsilon_{sh}(t_e) - \varepsilon_{sh}(t_b) \\ \varepsilon_{sh} &= \varepsilon_{cso}\beta_s(t) \\ \varepsilon_{cso} &= \varepsilon_s\left((f^{\prime}_c)_{28}\right)\beta_{RH} \\ \varepsilon_s\left((f^{\prime}_c)_{28}\right) &= \left[160 + 10\beta_{SC}\left(9 - \dfrac{(f^{\prime}_c)_{28}}{1.45}\right)\right] \times 10^{-6} \\ \beta_{RH} &= \begin{cases} -1.55\beta_{sRH} & \text{for } 40\% \leq RH < 99\% \\ 0.25 & \text{for } RH \geq 99\% \end{cases} \\ \beta_{sRH} &= 1 - \left(\dfrac{RH}{100\%}\right)^3 \\ \beta_s(t) &= \left[\dfrac{t}{350\left(\dfrac{h}{3.937\text{ in}}\right)^2 + t}\right]^{0.5} \\ h &= 2\left(\dfrac{V}{S}\right) \end{aligned})") },
      { _T("ACI209RelaxationSR.png"), _T(R"(\Delta f_{pR} = 0.1 f_{pe}\left(\dfrac{f_{pe}}{f_{py}} - 0.55\right)\left[\log\left(24(t_e)\right) - \log\left(24(t_b)\right)\right])") },
      { _T("ACI209RelaxationLR.png"), _T(R"(\Delta f_{pR} = 0.0222 f_{pe}\left(\dfrac{f_{pe}}{f_{py}} - 0.55\right)\left[\log\left(24(t_e)\right) - \log\left(24(t_b)\right)\right])") },
      { _T("CEBFIPRelaxationSR.png"), _T(R"(\begin{aligned} \rho &= 0.4\left(\dfrac{f_{pe}}{f_{pu}}\right) + 0.2 \\ k &= 0.12 \\ \Delta f_{pR} &= f_{pe}\,\dfrac{\rho}{3}\left[\left(\dfrac{24(t_e)}{1000}\right)^k - \left(\dfrac{24(t_b)}{1000}\right)^k\right] \end{aligned})") },
      { _T("CEBFIPRelaxationLR.png"), _T(R"(\begin{aligned} \rho &= \left(\dfrac{f_{pe}}{f_{pu}}\right)^2 - 1.2\left(\dfrac{f_{pe}}{f_{pu}}\right) + 0.37 \\ k &= 0.19 \\ \Delta f_{pR} &= f_{pe}\,\dfrac{\rho}{3}\left[\left(\dfrac{24(t_e)}{1000}\right)^k - \left(\dfrac{24(t_b)}{1000}\right)^k\right] \end{aligned})") },
   };

   const auto found = equations.find(picture);
   PRECONDITIONX(found != equations.end(), _T("There is no equation for this picture"));
   return WBFL::Reporter::Equation(std::_tstring(WBFL::Reporter::StyleManager::GetImagePath()) + picture, found->second);
}
