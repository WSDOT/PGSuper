Concrete Properties {#tg_concrete_properties}
======================================
Concrete material properties, namely Modulus of Elasticity, Creep, and Shrinkage, are highly dependent on mix designs and the properties of local aggregates. The material model used is based on NCHRP Report 496, Prestress Losses in Pretensioned High-Strength Concrete Bridge Girders. NCHRP Report 496 is the basis for the modulus of elasticity, creep, shrinkage, and prestress loss requirements in the AASHTO LRFD Bridge Design Specifications since 2005.

## Modulus of Elasticity
The modulus of elasticity is computed as

![](mod_e_2016.png)

> NOTE: Prior to the AASHTO LRFD 7th Edition 2014 with 2015 Interims the modulus of elasticity was computed as ![](mod_e.png)


## Creep
The creep coefficient is computed as

![](creep.png)

## Shrinkage
The shrinkage strain is computed as

![](shrinkage.png)



## Aggregate Correction Factors
The modulus of elasticity, creep, and shrinkage equations all include two aggregate correction factors, K1 and K2. The modulus of elasticity, creep, and shrinkage equations are developed for a national averaged based on samples from Nebraska, New Hampshire, Texas, and Washington. The aggregate correction factors account for the effects of local aggregates. The values of K1 and K2 are determined by research. 

A correction factor K1 = 1.0 corresponds to an equal average of all predicted values and all measured values. The correction factor K2 is based on the 90th percentile upper-bound and the 10th percentile lower-bound of a set of measured data.

The factors K1 and K2 for modulus of elasticity adjust the value computed from the concrete strength and unit weight. They are not applied to a modulus of elasticity that is input.

The correction factors were added to the AASHTO LRFD Bridge Design Specifications with the 2005 interim revisions to the 3rd Edition. They are not used for the modulus of elasticity, creep, or shrinkage when the project uses an earlier edition. For example, with f'c = 8 ksi, a unit weight of 0.150 kcf and K1 = 0.9, Ec is 5422 ksi for the 3rd Edition, 2004 and 0.9(5422) = 4880 ksi for the 2005 interims.

NCHRP Report 496 provides modulus of elasticity aggregate correction factors for Nebraska, New Hampshire, Texas, and Washington.
