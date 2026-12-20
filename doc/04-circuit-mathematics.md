# AS-04 — Circuit mathematics of the BA283/AV NV preamplifier

[Component model and fixture](04-component-model.md) · [Living specification](CIRCUIT-MODEL.md)

The circuit is the TR4–TR6 NV section of EX/10 283 with changes through D. The equations use the [14 nodes and component connections](04-component-model.md#nodes-and-board-connectivity) defined for that drawing. External feedback and gain connections are EH10067 R31 and the S1c branches. All voltage symbols are circuit variables unless assigned by a stated fixture. The examples below are symbolic and contain no measured operating points. [EX/10 283, p. 2, TR4–TR6](research/sources.md#neve-ba283) — source PDF p. 2 · [EH10067, pp. 1, 3 and 5, EK20149/R31](research/sources.md#neve-31102)

## Circuit laws and orientation

Set $v_V=0$. For any branch from $a$ to $b$, write $v_{ab}=v_a-v_b$ and count positive current from $a$ to $b$. Kirchhoff's current law (KCL) makes the signed sum of currents leaving each node zero. Kirchhoff's voltage law (KVL) makes the sum of oriented voltages around a closed loop zero. Node voltage differences enforce KVL directly. Ohm's law relates the two by $i_{a\to b}=v_{ab}/R$.

For example, the R11/R12 path and return along the node voltage references give $v_N-v_{C4\_B5}=v_{N,NFILT}+v_{NFILT,C4\_B5}$. In steady DC with ideal C12, both resistors carry the same current. During a transient the C12 current changes that relation. The KCL residual at `NFILT` is

$$
\frac{v_{NFILT}-v_N}{R_{11}}
+\frac{v_{NFILT}-v_{C4\_B5}}{R_{12}}
+C_{12}\frac{d v_{NFILT}}{dt}=0.
$$

For an ideal linear capacitor, $q=Cv_{ab}$ and $i_{a\to b}=d q/dt=C\,d v_{ab}/dt$. For instance, current from `B4` toward `U` through C8 is $C_8\,d(v_{B4}-v_U)/dt$. This direction agrees with the drawn positive terminal. Polarity is an operating constraint to inspect. The ideal equation gives neither leakage nor reverse-bias behaviour. [EX/10 283 p. 2, R11/R12/C12, C8](research/sources.md#neve-ba283) — source PDF p. 2

A general node row includes passive branches and terminal currents from nonlinear devices. At `E4`, with the TR4 emitter current $i_{E4}$ signed **into** the transistor, the row is

$$
\frac{v_{E4}}{R_{18}}+\frac{v_{E4}-v_{E6}}{R_{17}}
+C_{10}\frac{d(v_{E4}-v_{B4})}{dt}
+C_{17}\frac{d(v_{E4}-v_T)}{dt}
+i_{E4}=0.
$$

R17 links the final emitter back to TR4's emitter. C17 permits the external gain branch at T to modify the AC emitter impedance. Another loop takes the TR5 emitter signal through C14, EH R31, and C8 back to the TR4 base. The drive source loads U, while R16 also loads S. Both loops are part of the node equations, so the 18 kΩ value alone determines no closed-loop gain. [EX/10 283 p. 2, R16–R19, C8/C10/C14/C17](research/sources.md#neve-ba283) — source PDF p. 2 · [EH10067 p. 1, R31 and U/S/T](research/sources.md#neve-31102) — source PDF p. 1

## Nonlinear transistor currents

A useful teaching model is the static Ebers–Moll model. For any one of the drawn NPN devices, use base–emitter and base–collector voltages $v_{BE}$ and $v_{BC}$. Let $V_\theta=k_{\mathrm B}T_j/q_e$ be the thermal voltage, with junction temperature $T_j$ in kelvin and elementary charge $q_e$. The forward and reverse junction currents and three terminal currents, positive into the device, can be written as

$$
\begin{aligned}
i_F&=I_{ES}\big(e^{v_{BE}/V_\theta}-1\big),&
i_R&=I_{CS}\big(e^{v_{BC}/V_\theta}-1\big),\\
i_C&=\alpha_F i_F-i_R,&
i_E&=-i_F+\alpha_R i_R,\\
i_B&=-i_C-i_E.
\end{aligned}
$$

$I_{ES}$ and $I_{CS}$ are the junction scale currents and $\alpha_F,\alpha_R$ are the transport factors. The reciprocal ideal model has $\alpha_F I_{ES}=\alpha_R I_{CS}$. Forward active operation has a forward-biased BE junction and a reverse-biased BC junction. When reverse leakage is negligible and the forward current dominates, $i_C\approx I_S(e^{v_{BE}/V_\theta}-1)$ with $I_S=\alpha_F I_{ES}$, and $i_B\approx i_C/\beta_F$ with $\beta_F=\alpha_F/(1-\alpha_F)$. Increasing base-emitter voltage increases current nonlinearly. Large excursions can forward-bias BC or cut off the forward current, so the forward-active approximation alone cannot predict onset or recovery of clipping.

For TR4, $v_{BE}=v_{B4}-v_{E4}$ and $v_{BC}=v_{B4}-v_{C4\_B5}$. TR5 and TR6 use their own C/B/E nodes from the table. The framework is common to the devices, but fitted parameters and operating points can differ. The modified Gummel–Poon model in ngspice adds bias-dependent transport, output conductance, resistive voltage drops, junction charge and transit-time effects when the corresponding parameters are supplied. Junction charge contributes displacement currents as well as static transport currents. The equations above illustrate the current balance and exponential curvature. Their unnamed device parameters are symbolic. [EX/10 283 p. 2, TR4–TR6](research/sources.md#neve-ba283) — source PDF p. 2 · [ngspice 46 manual, sections 1.1.3 and 7.3.3](https://ngspice.sourceforge.io/docs/ngspice-46-manual.pdf#page=143)

## DC operating point and symbolic TR4 example

At steady DC, all ideal capacitors carry zero current. R11/R12 then act as series feed resistors from N to `C4_B5`. R13 feeds `C5_B6`. The collector nodes also drive the next transistor's base, so collector resistor current includes the next base current. R17, R18 and R10/R14/R15 remain in the bias network. For example, the current balance at `C4_B5` is $(v_{C4\_B5}-v_N)/(R_{11}+R_{12})+i_{C4}+i_{B5}=0$. C8, C14, C15 and C17 isolate the internal DC solution from the input, external S–U loop, output load and T switch branch in this idealization. A DC solution is a joint solution for all node voltages and terminal currents. [EX/10 283 p. 2, C8/C12/C14/C15/C17, R10–R15/R17/R18](research/sources.md#neve-ba283) — source PDF p. 2

To isolate the role of the DC bias path at TR4, temporarily hold $v_{E5}$ and $v_{E4}$ at symbolic trial values. The rest of the circuit sets them in the coupled solve. KCL at `B4` and `BIAS` gives

$$
\begin{aligned}
\frac{v_{B4}-v_{BIAS}}{R_{10}}+i_{B4}&=0,\\
\frac{v_{BIAS}-v_{E5}}{R_{14}}+\frac{v_{BIAS}}{R_{15}}
+\frac{v_{BIAS}-v_{B4}}{R_{10}}&=0.
\end{aligned}
$$

Define $R_p=R_{14}\parallel R_{15}$, $v_d=v_{E5}R_{15}/(R_{14}+R_{15})$ and $R_b=R_{10}+R_p$. Eliminating `BIAS` gives

$$
v_{B4}=v_d-R_b i_{B4}.
$$

Thus $v_d$ is the unloaded divider voltage and base current lowers it by the effective feed resistance. Substituting the simplified forward-active relation for TR4, with unknown symbolic $I_{S4},\beta_{F4}$, gives a scalar residual and its derivative for a trial $v_{B4}$.

$$
\begin{aligned}
F_b(v_{B4})&=\frac{v_{B4}-v_d}{R_b}
+\frac{I_{S4}}{\beta_{F4}}\left(e^{(v_{B4}-v_{E4})/V_\theta}-1\right),\\
F'_b(v_{B4})&=\frac{1}{R_b}+\frac{I_{S4}}{\beta_{F4}V_\theta}\,
e^{(v_{B4}-v_{E4})/V_\theta}.
\end{aligned}
$$

Solving $F_b=0$ gives the conditional base voltage. The update $v_{B4}^{(k+1)}=v_{B4}^{(k)}-F_b/F'_b$ applies with the held trial voltages. $F'_b$ has units A/V. In the actual circuit $v_{E5}$ and $v_{E4}$ are also unknowns, and their partial derivatives are part of the circuit Jacobian. C13 loads `BIAS` at AC even though its DC current vanishes, so the DC reduction alone is inadequate for a frequency-response calculation. [EX/10 283 p. 2, TR4/TR5 and R10/R14/R15/C13](research/sources.md#neve-ba283) — source PDF p. 2

## Small-signal linearization and symbolic gain branch

Write $v=v_0+\delta v$ and $i=i_0+\delta i$. The first derivative of each terminal current at the chosen DC solution gives the linearized current response. In the ideal forward-active approximation, $g_m=\partial i_C/\partial v_{BE}\approx I_{C0}/V_\theta$, provided the exponential dominates. The input resistance $r_\pi=(\partial i_B/\partial v_{BE})^{-1}\approx\beta_F/g_m$. A more complete model also has finite incremental output conductance, reverse coupling and a bias-dependent charge Jacobian. Capacitors contribute their admittances $sC$ at complex frequency $s=j\omega$. Solve the resulting linear system to obtain $H_G=\widetilde v_P/\widetilde v_G$ with source and load connected. Reporting $H_U=\widetilde v_P/\widetilde v_U$ as well distinguishes fixture drive loss from port-to-port gain. The AC solution is a tangent response around the DC bias. Finite-amplitude distortion requires the nonlinear equations. [ngspice 46 manual, section 1.2.2](https://ngspice.sourceforge.io/docs/ngspice-46-manual.pdf#page=40)

For the branch from `E4` through C17 and T to V, define $R_g$ as the selected external resistor and $R_\star=R_{19}\parallel R_g$, taking $1/R_g=0$ for the open case. With ideal parts, its small-signal admittance at `E4` is exactly

$$
Y_T(s)=\frac{1}{1/(sC_{17})+R_\star}
      =\frac{sC_{17}}{1+sC_{17}R_\star}.
$$

This tends to zero at DC and to $1/R_\star$ at high frequency. Reducing the selected resistance increases the high-frequency shunt admittance of **this branch**. That is a connectivity and limiting-case test independent of the transistor model. The same emitter node also sees R18, R17 to a moving `E6`, C10 to `B4`, and TR4. The complete response therefore has more than this branch's single time constant, and a branch comparison alone gives no proof of the assembled amplifier's gain ordering at all frequencies. [EX/10 283 p. 2, R17–R19/C10/C17](research/sources.md#neve-ba283) — source PDF p. 2 · [EH10067 pp. 1, 3 and 5, R11/R16/S1c](research/sources.md#neve-31102)

## Circuit Jacobian and transient solution

Modified nodal analysis collects the non-reference node voltages and any auxiliary currents, such as the ideal rail source current, into a vector $x$. Write the algebraic current and voltage residuals as $f(x,t)$ and the stored charge contributions as $q(x)$, with zero entries for rows without stored charge. The circuit equations have the form

$$
f(x,t)+\frac{d q(x)}{dt}=0.
$$

Each resistor contributes a conductance stamp to its two KCL rows. Each transistor contributes terminal currents and their voltage derivatives to its C/B/E rows. An ideal voltage source adds a branch-current unknown and a voltage constraint. These constructions enforce the reference, current orientation and connections of the specification. [Ho, Ruehli and Brennan, The Modified Nodal Approach to Network Analysis](https://faculty.sist.shanghaitech.edu.cn/faculty/zhoupq/Teaching/Fall16/Assignments/Ref2-MNA.pdf)

For a DC solve, time derivatives vanish. At trial $x_k$, form the Jacobian $J_k=\partial f/\partial x$ and solve $J_k\Delta x=-f(x_k)$. Update $x_{k+1}=x_k+\lambda\Delta x$, with a damping factor $0<\lambda\leq1$ if needed. The derivatives in the conditional TR4 example are entries in this larger system. Check both residuals and update sizes. Solver convergence shows consistency with the chosen equations and tolerances. It does not establish that the operating point matches an original unit.

Linearization of the full equation at $x_0$ gives the AC matrix $G+j\omega C_q$, where $G=(\partial f/\partial x)_{x_0}$ and $C_q=(\partial q/\partial x)_{x_0}$. For a transparent transient example, backward Euler approximates $d q/dt$ by $[q(x_n)-q(x_{n-1})]/h$ over step $h$. Newton's method now uses the residual $f(x_n,t_n)+[q(x_n)-q(x_{n-1})]/h$ and Jacobian $G_n+C_{q,n}/h$, evaluated at each trial iterate for $x_n$. A linear capacitor then contributes a conductance $C/h$ and a known term from its last voltage. ngspice supports other integration choices. The backward Euler example makes the step dependence explicit and motivates the [convergence and reproducibility checks](04-component-model.md#future-validation-plan). [ngspice 46 manual, sections 1.1, 1.2 and 1.4](https://ngspice.sourceforge.io/docs/ngspice-46-manual.pdf#page=36)
