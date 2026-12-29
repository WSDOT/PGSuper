Lifting {#ug_library_dialogs_project_criteria_lifting}
==============================================
Define project criteria for allowable stresses and stability analysis during lifting.

Factors of Safety
------------------
Define the minimum factors of safety for the girder stability analysis.

Item | Description
-----|------------
Cracking | Enter the minimum factor of safety against cracking of the section during handling in the casting yard.
Failure | Enter the minimum factor of safety against failure of the section during handling in the casting yard.

> NOTE: Refer to the discussion Girder @ref tg_stability in the @ref technical_guide for more information about girder stability analysis and recommended factors of safety.

Modulus of Rupture for Cracking Moment
---------------------------------------
Define the coefficient for computing the modulus of rupture, which is used for computing the cracking moment in the stability analysis.

Lifting Analysis Parameters
-------------------
Define lifting stability analysis parameters

Item | Description
-----|---------------
Impact Up/Down | Enter the factor in percent that dead load force effects are to be increased due to dynamic effects during lifting. The factor to be applied to the static load shall be taken as: (1 + IM/100). For example, a downward factor of 50.0 would increase vertical forces and stresses during lifting by 50%. An upward factor of 30.0 would decrease vertical forces and stresses during lifting by 30%. The factor must be between zero and 100.0.
Height of Pick Point Above Top of Girder | Enter the height of the rigid pick point of the top of the girder. Stability during lifting can be improved by increasing this value. The height can be increased by the use of gussets or other lifting devices. The lifting device must be rigid.
Lifting Loop Placement Tolerance | Enter the lateral tolerance for placement of lifting loops at the centerline of the top flange of the girder.
Sweep | Enter the girder sweep expected for manufacturers in your area. The sweep is the horizontal deviation of the girder from end to end along the total length of the girder.
Min Angle of Inclination of Lifting Cable | Enter the minimum expected angle of inclination for the lifting cables as measured from the horizontal. The angle must be more than 0 and not more than 90 degrees. Angled lifting cables induce compression and moment into the girder. This effect is accounted for in the lifting analysis. If the compression, including impact, is not less than the critical load of the girder, the girder buckles laterally and is reported as unstable for lifting.

Allowable Concrete Stresses
------------------------------

Girder stresses can be computed either with or without consideration for the stability equilibrium angle. Use the drop down list to select an option.

Item | Description
-----|----------------
Compressive Stress - General | Enter the coefficient for the allowable concrete compressive stress for the general bending case (girder selfweight + prestress).
Compressive Stress - With lateral bending | Enter the coefficient for the allowable concrete compressive stress for the cases that include lateral bending due to girder tilt and wind.
Tensile Stress - in areas without sufficient bonded reinforcement | Enter the coefficient for the allowable tensile stress. Check the "But not greater than" box to establish an upper limit on the allowable tensile stress.
Tensile Stress - in areas with sufficient bonded reinforcement | Enter the coefficient for the allowable tensile stress.

> NOTE: See @ref tg_longitudinal_reinforcement in the @ref technical_guide for a discussion describing how longitudinal reinforcement in the girder factors into the determination of the allowable tensile stress.
