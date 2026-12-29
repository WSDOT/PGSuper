Defining Concrete {#ug_girder_modeling_defining_concrete}
==============================================
The concrete material models used in PGSplice are time-dependent. The concrete strength is taken to be a function of the age of the concrete.

> TIP: We define concrete age the time since the concrete was cast.

The specific time-dependent concrete models are discussed in @ref tg_time_dependent_material_models in the @ref technical_guide. Here we will discuss how to define the concrete model input parameters for a precast-segment.

> NOTE: The information present here is applicable to all concrete components in the bridge.

Here we see the concrete definition for a precast segment.
![](SegmentConcrete.png)

The time-dependent concrete model is defined by time variation parameters and a single concrete strength at a specified time. The time variation parameters depend on the specific time-dependent model we are using. We'll discuss this below.

The concrete strength parameter can be f'ci or f'c. Select the concrete strength type and enter the value. The age associated with f'ci is defined in the Construct Segments activity and the age associated with f'c is taken to be 28 days.

The time variation parameters can be modified by pressing [More Properties...]. In the Concrete Details window there will be a tab for the specific time-dependent concrete model. 

![](CEBFIPModel.png)

The figure above shows the parameters for the CEB-FIP model. You can select the concrete type and use the time variation parameters defined by CEB-FIP or you can enter your own parameters.

If you want to have f'ci and f'c be specific values, press [Compute Time Parameters...]. Enter f'ci and f'c and time variations parameters will be computed that fits the concrete strength curve through the points corresponding to the age and values for f'ci and f'c.

![](ComputeTimeParameters.png)

The computed parameters depend on the age of the concrete at f'ci. If you change the curing duration in the timeline later, PGSplice computes the parameters again so the curve has the same f'ci at the new age and the same f'c at 28 days. Parameters that you entered yourself, or that come from the tables, are not changed.

For example, with f'ci = 4.899 ksi and f'c = 5.900 ksi, the ACI 209 parameters are a = 0.212 days and b = 0.9924 for release at 1 day, and a = 0.687 days and b = 0.9755 for release at 3 days.

If there isn't a curve through both strengths at the new age, such as an age of 28 days or more, the parameters stay as they were and there is a warning in the Status Center.

> NOTE: Files saved by earlier versions don't tell if the parameters were computed. PGSplice recognizes computed ACI 209 parameters because they satisfy a/28 + b = 1. If the curing duration was changed after they were computed, they are computed again when the file is opened, and there is a message in the Status Center.
