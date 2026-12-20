# AS-11 — Nonlinear BA283/AV NV model and solver investigation

For a future prototype, start with a charge-based modified nodal formulation of the complete isolated NV circuit. Use backward Euler as a baseline for debugging and compare it with trapezoidal integration on the same equations. This is a candidate for evaluation. The integration method, fixed-rate step, oversampling, numerical limits and failure policy still require evidence. [Issue #11](https://github.com/kazeed/amber-signal/issues/11)

## Electrical boundary

The fixture uses the EX/10 283 through-D NV section, EH10067 R31 (18 kΩ between S and U), and the externally open, 330 Ω and 120 Ω local T–V branches. R19 (1.8 kΩ) remains in all three. V is the voltage reference. N is held at +15 V relative to V, G drives U through 1 kΩ, and P sees a 100 kΩ external load in parallel with R20. The passives are ideal. The 25 °C circuit uses the AS-09 pinned 2N3904 substitute at TR4–TR6. The drawing specifies BC184C. The input transformer, switch transitions, BA284 and other module circuitry are outside this model. [EX/10 283 p. 2](research/sources.md#neve-ba283) — source PDF p. 2 · [EH10067 pp. 1, 3 and 5](research/sources.md#neve-31102) — source PDF p. 1 · [AS-09 fixture](09-ngspice-reference.md#electrical-boundary-and-audit) · [Netlist and source map](../tools/ngspice/ba283-nv/traceability.csv)

## Transistor equations and provenance

The transistor carries two distinct kinds of current. Conducted current describes carriers flowing at the present junction voltages. Displacement current describes changing stored charge. Both feed the same circuit nodes. A model made of static nonlinear gains would omit the second mechanism and would also omit how the stage's changing currents load its feedback paths.

| Instance | External C | External B | External E |
| --- | --- | --- | --- |
| TR4 | C4_B5 | B4 | E4 |
| TR5 | C5_B6 | C4_B5 | E5 |
| TR6 | N | C5_B6 | E6 |

For each transistor, distinguish the board pads C and B from internal nodes C′ and B′. Put RC from C to C′ and RB from B to B′. RE is zero for this card, so E′ is E. Define the intrinsic voltages $u=v_{B′}-v_E$ and $w=v_{B′}-v_{C′}$. The C/B/E order in the deck is electrical and assigns no physical package pin numbers.

| Group | Explicit model card terms | Relevant defaults and effect |
| --- | --- | --- |
| Transport and base currents | IS 6.734 fA, BF 416.4, BR 0.7371, ISE 6.734 fA, NE 1.259, ISC 0, NC 2 | Level 1, NF = NR = 1, unit area and multiplicity. With IBE and IBC unspecified, both transport diodes use IS. NC has no active leakage term when ISC is zero. |
| Base charge and bias dependence | VAF 74.03 V, IKF 66.78 mA, IKR 0 | No reverse Early term or reverse roll-off. NKF defaults to 0.5. The forward transport and base currents influence bias, gain compression and asymmetric limits. |
| Series resistances | RB 10 Ω, RC 1 Ω | RBM defaults to RB, IRB = 0, RE = 0. No extra quasi-saturation epi-resistance branch is enabled. |
| Junction charge | CJE 4.493 pF, VJE 0.75 V, MJE 0.2593, CJC 3.638 pF, VJC 0.75 V, MJC 0.3085, FC 0.5 | XCJC = 1 keeps the collector junction charge on B′–C′. CJS and ISS default to 0. The omitted substrate pin is tied to V. The numerical substrate shunt remains. |
| Transit and temperature | TF 301.2 ps, TR 239.5 ns, XTF 2, VTF 4 V, ITF 0.4 A, XTB 1.5, EG 1.11 eV, XTI 3 | PTF = 0, so there is no device excess-phase delay. The bench sets TNOM = 27 °C and TEMP = 25 °C. Default temperature laws adjust current scales, gain, depletion capacitance and potential. Self-heating, noise and device spread are outside the investigation. |

Numbers in the card are nominal model parameters. Use the installed ngspice version's temperature transformation before evaluating the intrinsic functions. For example, with absolute temperatures $T$ and $T_0$, let $V_\theta=kT/q$, $r=T/T_0$ and $L=(r-1)E_G/V_\theta+XTI\ln(r)$ using EG numerically in electron-volts for a singly charged carrier. For these defaults, $I_S(T)=I_S\exp(L)$, $\beta_{F,R}(T)=\beta_{F,R}r^{XTB}$ and $I_{SE}(T)=I_{SE}\exp(L/NE)/r^{XTB}$. The depletion laws below use ngspice's temperature-adjusted $C_0$ and $\phi$ from `bjttemp.c`, including its built-in potential and capacitance corrections. Retain the upstream temperature equations if implementing parity. A fixed-temperature prototype could precompute their results once at initialization, with no approximation at that temperature. [Pinned model and digest](09-ngspice-reference.md#simulator-and-model-provenance) · [ngspice 36 BJT manual](https://mirrors.aliyun.com/macports/distfiles/ngspice/ngspice-36-manual.pdf#page=134) · [Temperature code](https://github.com/ngspice/ngspice/blob/1a6a9e6bb60ad8d07ecbfb3f35dea22379fb73e9/src/spicelib/devices/bjt/bjttemp.c)

### Conducted current

For normal forward and moderately reverse voltages, write $D(v;I,n)=I\operatorname{expm1}(v/(nV_\theta))$. Below $v=-3nV_\theta$, ngspice 36 instead evaluates $-I[1+(3nV_\theta/(ev))^3]$, where $e$ is Euler's number. These branches meet with matching first derivatives. This continuation is part of the simulator's constitutive equation. Newton voltage limiting is a separate numerical mechanism that constrains the path of iterates. Define

$$
\begin{aligned}
J_F &= D(u;I_S,1), & J_R &= D(w;I_S,1),\\
Q_B &= \frac{1+\sqrt{1+4J_F/I_{KF}}}{2(1-w/V_{AF})},&
J_X &= (J_F-J_R)/Q_B,\\
J_{BE} &= J_F/\beta_F+D(u;I_{SE},N_E)+g_{min}u,&
J_{BC} &= J_R/\beta_R+g_{min}w .
\end{aligned}
$$

The formula for $Q_B$ is the pinned-card specialization over the physical region probed here. The implementation guards its square root outside that region. $Q_B$ is a dimensionless base-charge factor and $J_X$ is the signed C′-to-E transport current. The intrinsic conduction currents positive into the device are

$$
i_{B′}=J_{BE}+J_{BC},\qquad
i_{C′}=J_X-J_{BC},\qquad
i_E=-J_X-J_{BE}.
$$

With the default vertical substrate and zero CJS/ISS, the numerical substrate stamp adds $g_{min}v_{C′}$ from C′ to V, with the opposite term at V. The AS-09 final fixture uses $g_{min}=10^{-12}$ S. It is not sourced leakage data. At DC, check the device's reported `@ic` and `@ib` against the expressions above before adding the separate substrate stamp. ngspice 36 reports the internal collector-current state in `@ic`. For terminal KCL use the resistor drop at C or include the substrate correction explicitly. [Current and stamp conventions](https://github.com/ngspice/ngspice/blob/1a6a9e6bb60ad8d07ecbfb3f35dea22379fb73e9/src/spicelib/devices/bjt/bjtload.c) · [Instance output conventions](https://github.com/ngspice/ngspice/blob/1a6a9e6bb60ad8d07ecbfb3f35dea22379fb73e9/src/spicelib/devices/bjt/bjtask.c)

### Stored charge

For a junction with corrected zero-bias capacitance $C_0$, potential $\phi$, and grading factor $m$, the depletion charge below $v_f=FC\,\phi$ is
$$
q_d(v)=\frac{C_0\phi}{1-m}\left[1-(1-v/\phi)^{1-m}\right].
$$
Above $v_f$ the source continues the capacitance with its tangent at $v_f$. Writing $\Delta=v-v_f$, integrate it as $q_d(v_f)+C_f\Delta+C'_f\Delta^2/2$, with $C_f=C_0(1-FC)^{-m}$ and $C'_f=m C_0(1-FC)^{-m-1}/\phi$. This preserves charge and differential capacitance at the join and avoids a singular depletion term beyond its range. Separation of depletion and diffusion charge matters during a voltage swing large enough to forward-bias BC.

For the supplied card and $u>0$, set
$$
J_F^*=\frac{J_F}{Q_B}
\left[1+XTF\exp\left(\frac{w}{1.44\,VTF}\right)
\left(\frac{J_F}{J_F+ITF}\right)^2\right].
$$
For $u\leq 0$ the ngspice 36 charge code uses $J_F^*=J_F$. Then $q_{BE}=q_{d,BE}(u)+TF\,J_F^*$ and $q_{BC}=q_{d,BC}(w)+TR\,J_R$. The BE diffusion term depends on BC voltage. Retain that cross derivative in the charge Jacobian. Stamp $+q_{BE}+q_{BC}$ at B′, $-q_{BC}$ at C′, and $-q_{BE}$ at E. The sum is zero, so integrating displacement current this way conserves charge between circuit nodes. The two charge functions and their derivatives replace any assumption of a fixed device capacitance under overload. [ngspice 36 charge and derivative implementation](https://github.com/ngspice/ngspice/blob/1a6a9e6bb60ad8d07ecbfb3f35dea22379fb73e9/src/spicelib/devices/bjt/bjtload.c)

## Full circuit KCL and feedback

Read each table row as a sum of currents **leaving** the named node, set equal to zero. A resistor entry `R(a,b)` means $(v_a-v_b)/R$. A capacitor entry `C(a,b)` means $d[C(v_a-v_b)]/dt$. The labels C, B and E identify currents into the named external transistor pads. V is zero by definition. `R_T` is the external shunt, whose term is absent in the open case.

| Unknown board node | Resistive terms leaving the row node | Charge derivative and device terms |
| --- | --- | --- |
| U | Rsource(U,G), R9(U,V), EH R31(U,S) | C8(U,B4) |
| P | Rload(P,V), R20(P,V) | C15(P,E6) |
| S | R16(S,V), EH R31(S,U) | C14(S,E5) |
| T | R19(T,V), R_T(T,V) | C17(T,E4) |
| B4 | R10(B4,BIAS) | C8(B4,U), C9(B4,C4_B5), C10(B4,E4), TR4 B |
| C4_B5 | R12(C4_B5,NFILT) | C9(C4_B5,B4), C11(C4_B5,V), TR4 C, TR5 B |
| E4 | R17(E4,E6), R18(E4,V) | C10(E4,B4), C17(E4,T), TR4 E |
| C5_B6 | R13(C5_B6,N) | TR5 C, TR6 B |
| E5 | R14(E5,BIAS) | C14(E5,S), TR5 E |
| E6 | R17(E6,E4) | C15(E6,P), C16(E6,V), TR6 E |
| BIAS | R10(BIAS,B4), R14(BIAS,E5), R15(BIAS,V) | C13(BIAS,V) |
| NFILT | R11(NFILT,N), R12(NFILT,C4_B5) | C12(NFILT,V) |

For each device, the B pad current equals $(v_B-v_{B′})/R_B$ and the C pad current equals $(v_C-v_{C′})/R_C$. The B′ equation includes the opposite RB current, the B′ conduction current and the B′ charge derivative. The C′ equation includes the opposite RC current, intrinsic C′ conduction and charge, and the substrate shunt to V. The emitter row uses the E conduction current and $-\dot q_{BE}$. Rail current delivered at N is the sum of currents into R11, R13 and TR6 C. At V the signed returns close the same current balance. This table is the row expansion of the signed branch-incidence stamp. It applies without removing the coupled feedback variables. [AS-09 source map](../tools/ngspice/ba283-nv/traceability.csv)

EH R31 links the TR5 emitter signal through C14, S, U and C8 back to the TR4 base. The 1 kΩ source and R9 load U, and R16 loads S. R17 couples TR6 emitter back to E4. C17 and $R_{19}\parallel R_T$ change how strongly E4 is shunted as frequency rises. The corresponding complex branch admittance is $sC_{17}/(1+sC_{17}(R_{19}\parallel R_T))$, which vanishes at DC. All these branches appear together in the same residual and its Jacobian. A software delay around either feedback path would change that residual and the phase of the modeled circuit. [AS-04 gain-branch derivation](04-circuit-mathematics.md#small-signal-linearization-and-symbolic-gain-branch) · [AS-10 phase evidence](10-linear-characterization.md#gain-and-phase)

## State and solution

Use grounded modified nodal analysis, eliminating the known ideal G and N voltages for this bench. With these boundaries there are 12 unknown board voltages and six internal B′/C′ voltages. The simulator retains ideal-source constraints and internal nodes. Its reported 23 equations include its reference bookkeeping and are a different dimension from this 18-voltage candidate. A different supply or source topology can add unknowns. Keep ideal-source currents as MNA unknowns when their voltage constraints cannot be eliminated. [AS-09 solver statistics](09-ngspice-reference.md#solver-characterization-and-as-10)

Write the node residual as
$$
f(x,t)+\frac{d}{dt}q(x)=0 .
$$
Here $f$ sums conduction and source contributions and $q$ is signed charge assembled onto nodes. Charge is a function of voltage and need not be duplicated as an independent unknown. Store previous accepted charges for integration. The ten board capacitor branches have independent incidence columns. The transistor core adds two charge branches for each device. In this fixed fixture the resulting charge incidence rank is 16. The two charge-free directions correspond to C5_B6 and a common shift of the E5–S group with TR5 intrinsic nodes. At bias the junction differential capacitances support the rank. Algebraic directions still need KCL, so inverting the charge Jacobian as if it were an ordinary differential equation is inappropriate. The 16-rank observation is structural and is no guarantee of good conditioning under every drive.

- **DC bias.** Solve $f(x_0,0)=0$ at the zero-input boundary. Initialize the capacitor and junction charges from $q(x_0)$. C8, C14, C15 and C17 then carry their DC bias voltages and zero current. Initializing their charges to zero would simulate an unrelated turn-on transient.
- **AC tangent.** At the bias point solve with $G+j\omega C_q$, where $G=\partial f/\partial x$ and $C_q=\partial q/\partial x$. This is the form compared against the AS-10 gain, phase and terminated impedance measurements.
- **Nonlinear transient.** Recalculate both $f$ and $q$ at each trial voltage. For a step of size $h$ the backward Euler residual is $f_n+(q_n-q_{n-1})/h$. Trapezoidal integration uses $f_n+f_{n-1}+2(q_n-q_{n-1})/h$ where charge is dynamic. Enforce algebraic constraints at the new time, without propagating a previous algebraic residual. The Newton Jacobian is $G_n+C_{q,n}/h$ or $G_n+2C_{q,n}/h$, respectively. Time-align changes in G or an experimentally specified shunt to the integrator boundary. Keep the charge history consistent across changes.

## Numerical methods and feasibility

| Candidate | Why evaluate it | What the evidence must establish |
| --- | --- | --- |
| Newton with a scaled, pivoted dense solve | For 18 unknown voltages it is a straightforward baseline. A fresh Jacobian follows the bias and conduction regions, including charge cross derivatives. | Compare undamped Newton against a capped backtracking line search from the previous accepted state or predictor. Check residual decline, worst iteration count and ill-conditioned pivots. A factorization succeeding does not establish a converged nonlinear solution. |
| Analytical Jacobian, with other derivatives as checks | Differentiate the branch functions once and stamp only touched rows. Numerical differentiation gives an independent offline check. Forward-mode automatic differentiation is another independent comparator for the same piecewise model. | Use directional finite differences at several perturbation sizes and either side of depletion/limiting joins. Compare solved residuals and timing before choosing. Differencing every variable at audio rate adds evaluations and cancellation sensitivity. AD can differentiate a wrong model exactly and can also add cost. |
| Backward Euler | First order, A-stable and damps very fast linear modes. Provides a diagnostic baseline for stiff onset and recovery. | Measure frequency/phase error, excess damping and edge distortion at the actual fixed steps before using it as a production method or fallback. |
| Trapezoidal | Second order for smooth inputs and A-stable on linear test modes. It can preserve more audible-band phase accuracy at the same step. | Stress stiff excitations, switching and cutoff. Its amplification factor for very fast stable modes tends to −1, so traces can alternate rather than decay. A-stability does not imply reliable Newton convergence or freedom from ringing. |
| Exact linear elimination, then possible model reduction | Schur elimination of linear rows preserves their algebraic feedback when charge history is updated from the solved full state. A reduced BJT or charge model could reduce work later. | Benchmark fill, conditioning and worst-case cost. Dropping charge, RC/RB, a feedback branch or reverse transport may alter bandwidth, input impedance, harmonics or recovery. Compare each change against the complete SPICE fixture and obtain approval before adopting it. |

For a scalar stable mode with $z=h\lambda$, backward Euler has amplification $1/(1-z)$ and trapezoidal has $(1+z/2)/(1-z/2)$. The first tends to zero and the second tends to −1 as $z$ moves far left. This explains the opposite trade-offs at a fast edge more directly than the integration orders alone. [ngspice 36 integration coefficients](https://github.com/ngspice/ngspice/blob/1a6a9e6bb60ad8d07ecbfb3f35dea22379fb73e9/src/maths/ni/nicomcof.c)

Scale voltage updates and KCL rows before pivoting. At 48 kHz, the board capacitors alone give BE companion conductances ranging from 4.8 µS (C9) to 19.2 S (C17). The ratio of four million is a scale contrast, not a condition number. Use characteristic voltages and branch current scales, record the scaled reciprocal-condition estimate, minimum pivot, pivot growth and normalized linear backward error. Check the original-unit KCL after solving. Measure the scaled matrix across gain settings, overload and rate changes before choosing between dense and sparse implementations. For scale only, a dense 18-by-18 factorization costs about 3,900 floating-point operations per Newton iteration, before triangular solves, model evaluation and oversampling. Timing depends strongly on iteration count, device functions, implementation and CPU.

### Convergence contract for a prototype

The following values are proposed numerical diagnostics for a double-precision prototype. They are distinct from the provisional AS-05 model-error budgets.

1. For each node require $|F_i|\le I_a+I_r\sum_b|i_{ib}|$, using oriented contributions to the discretized KCL, including charge-history current. Start with $I_a=10^{-10}$ A and $I_r=10^{-7}$. Also require each accepted update to satisfy $|\Delta x_i|\le V_a+V_r\max(|x_i|,|x_i^{old}|)$, with $V_a=10^{-8}$ V and $V_r=10^{-7}$. Apply a voltage residual test to any retained source constraints. Require finite values and both tests, so a tiny damped update or cancellation alone cannot declare convergence.
2. Record normalized backward error $\|J\Delta x+F\|_\infty/(\|J\|_\infty\|\Delta x\|_\infty+\|F\|_\infty)$ on the scaled linear system. Reject non-finite arithmetic or rank-deficient pivots. Flag ill-conditioning when plausible root perturbation could exceed the requested update or parity margins. Use direction/step rejection and a bounded damping schedule. Re-evaluate the **original** equations without active limiting at the accepted root.
3. At initialization, validate the zero-input bias, component polarities and transistor currents. If Newton fails, try bounded continuation outside the audio callback by stepping the rail and source toward the fixture and lowering a temporary junction shunt to its declared final value. Recheck the target residual under normal conductances. Continuation failure or multiple plausible roots needs investigation. The existing bias point converged directly in ngspice.
4. Commit new charges and integration history atomically only after convergence. On a failed trial, leave the last accepted state intact and count the event. Profile an explicitly bounded retry policy, such as a staged damped retry or a bounded subdivision whose output and timing are both specified. Any action after that ceiling, including discontinuity handling or a controlled reset, needs measurable recovery criteria and review. Repeated failure is a failed test even if output remains finite. Avoid unbounded continuation in the callback.
5. On sample-rate change, preserve physically stored charges where possible, recompute step coefficients and rebuild algebraic consistency at the new boundary. Reinitialize history from the accepted state with a supported startup method. For denormals, measure long silence/recovery tails and scope any floating-point mode changes or explicit zeroing to a validated numerical floor. Check block partition invariance and repeated reset, rate and parameter transitions.

A fixed-rate prototype should test the four approved host rates (44.1, 48, 88.2 and 96 kHz) at native rate and selected oversampling factors, with a fixed maximum work envelope per sample and no allocator or blocking calls in the callback. Sweep distortion, folds, phase and latency before choosing an oversampling factor. Preserve calibrated levels. The provisional D05 latency objective of 1 ms and D06 CPU/host workload criteria are review targets. Benchmark on the specified Windows/Cubase configuration and report worst-case and tail timings, missed deadlines and added latency. ngspice's adaptive step counts and desktop execution times cannot substitute for these measurements. [AS-05 decision record and budgets](05-scope-and-acceptance.md#owner-decision-record)

## Executed diagnostics

The original passive stamps were checked row by row against the AS-09 source map. The model conventions were checked against Ubuntu's source package for the installed ngspice 36 `36+ds-1ubuntu0.1` on Ubuntu 22.04.1 x64 WSL2. Its BJT load, setup, temperature and instance-output files matched ngspice's upstream `ngspice-36` source at commit `1a6a9e6bb60ad8d07ecbfb3f35dea22379fb73e9`. The source archives matched the package manifest's SHA-256 values. [Ubuntu package](https://launchpad.net/ubuntu/+source/ngspice/36+ds-1ubuntu0.1) · [Upstream source](https://github.com/ngspice/ngspice/tree/1a6a9e6bb60ad8d07ecbfb3f35dea22379fb73e9/src/spicelib/devices/bjt)

### Bias and small-signal limit

The projected intrinsic collector and base currents differ from ngspice at the three refined AS-09 bias points by at most $4.1\times10^{-20}$ A. Central differences with 1 µV perturbations of the intrinsic voltages differ from the exported DC conductance combinations by at most $2.6\times10^{-11}$ S. For example, $\partial i_{C′}/\partial u=g_m+g_o$ and $\partial i_{C′}/\partial w=-g_o-g_\mu$. These checks compare local equations at supplied junction voltages. The probe does not solve the coupled circuit itself. AS-09's full-circuit refined bias of 4.379919 mA is invariant across the three external T cases. AS-10 confirmed the small-signal agreement of 50–100 µV peak, 1 kHz signals and AC and separated tolerance effects from maximum timestep effects at that amplitude. [AS-09 bias](09-ngspice-reference.md#dc-bias-and-connectivity) · [AS-10 numerical confidence](10-linear-characterization.md#numerical-confidence)

At 1 nV peak, the apparent P/G gain differs when G's sine is inverted. The probe normalizes each P fundamental by its own signed G fundamental and uses the last ten cycles of a 50 ms run. A linearized model gives the same complex ratio for either sign.

| External T–V | P/G with positive sine (dB) | P/G with inverted sine (dB) | Absolute difference (dB) |
| --- | ---: | ---: | ---: |
| Open | 16.89490 | 16.82462 | 0.07028 |
| 330 Ω | 21.97361 | 21.78854 | 0.18507 |
| 120 Ω | 26.66303 | 26.38303 | 0.28001 |

Turning ngspice bypass off at the same tolerance reproduced the values exactly. Changing only tolerance to `reltol=1e-8 vntol=1e-12 abstol=1e-17` failed all six polarity/shunt runs at the initial timestep with `trouble with node "xnv.c5_b6"`. These failures are recorded in the evidence and raw logs. A preliminary intermediate case (`1e-6/1e-10 V/1e-15 A`, open, positive sine) exceeded the 90 s wall-clock limit before exporting a trace. That was a timeout, with no established solver failure mechanism. The 1 nV result remains numerically unassessed. Test a sequence of amplitudes between 50 µV and 1 nV with initialization and error estimates before inferring a floor or attributing a polarity effect to the transistor physics.

### Abrupt drive and integration

The PWL generator starts at 0 V, ramps to +20 mV between 2 and 2.001 ms, crosses to −20 mV between 5 and 5.001 ms and returns to zero between 8 and 8.001 ms. The run ends at 20 ms. Refined nonlinear tolerances and the 0.5 µs export grid are held fixed. Trapezoidal runs use 1.25 or 0.3125 µs maximum internal steps. Order-one Gear (backward Euler) uses 1.25 µs. ngspice adapts its accepted steps within those limits. The table compares maximum sampled output difference to the finer trapezoidal trace, which serves as a comparator with its own discretization and export interpolation error.

| External T–V | Trap 1.25 µs deviation (mV) | BE 1.25 µs deviation (mV) | Rejected trial points, trap / fine trap / BE |
| --- | ---: | ---: | ---: |
| Open | 4.53 | 9.69 | 5 / 2 / 168 |
| 330 Ω | 4.23 | 14.43 | 12 / 6 / 230 |
| 120 Ω | 7.48 | 14.13 | 9 / 4 / 264 |

The differences peak within 3 µs of the sharp edges. This experiment supports comparing integrators at matched fixed steps before selection. It cannot rank real-time cost or separate adaptive step placement from truncation error. A 1 µs input edge also carries energy well above the audio band. A later host-rate experiment must declare input reconstruction and oversampling filters rather than comparing such an edge to an unqualified sampled step.

### Cutoff, saturation and burst recovery

The 120 Ω burst uses the unchanged corrected AS-09 1 kHz drive, 100 µV baseline and 0.5 V peak plateau. The extra intrinsic probes produced a byte-identical AS-09 waveform, and the original source-envelope check passed. The table pairs intrinsic VBE and VBC at maximum VBC on the *native adaptive plateau grid*. Minimum VBE can occur at a different time. The drive ratio divides positive forward diode drive by its zero-input value and is clipped to zero for a zero or negative diode drive. This diagnostic ratio omits reverse transport and displacement currents, so it is not the collector current.

| Device | VBE / VBC at peak VBC (V) | Minimum VBE (V) | Minimum forward drive / bias | Pre-burst to peak signed BC charge (pC) |
| --- | ---: | ---: | ---: | ---: |
| TR4 | 0.648 / +0.612 | +0.292 | 3.18 × 10⁻⁶ | −4.14 to +28.96 |
| TR5 | 0.694 / +0.606 | −0.529 | 0 | −12.60 to +23.41 |
| TR6 | 0.717 / −0.186 | +0.647 | 0.153 | −15.13 to −0.65 |

TR4 and TR5 each reach simultaneous forward BE and BC bias, consistent with saturation. Elsewhere in the plateau TR4 nearly stops forward injection, and TR5's BE junction becomes reverse-biased. Use this evidence to test recovery and robustness of junction-state updates. TR6 stays reverse-biased at BC on this sampled plateau. The charge columns are signed model charges. Evaluating the temperature-corrected charge equations on the pre-burst sample and on each device's peak VBC sample agreed with the two ngspice charge vectors within 3.3 × 10⁻²⁷ C. This checks both charge equations at the sampled voltages. Numerical integration and recovery still need separate comparisons.

The run accepted 328,252 points and rejected 6,132 trial points. It completed with 4.042 dB of compression. The five-cycle recovery criterion stayed unmet through 249 ms, with the last cycle 1.074 dB below baseline. The slow board capacitor states and the junction charges are both present in the model. This run does not attribute the long tail to a particular charge branch or establish recovery in hardware. [AS-09 corrected burst](09-ngspice-reference.md#overload-and-recovery)

## Validation sequence before choosing a solver

| Experiment | Measurements and decision evidence |
| --- | --- |
| Bias, tiny signals and polarity | Match the DC node voltages/currents and junction regions, then compare complex AC and coherent 50–100 µV transient ratios in every gain case. Lower amplitude in controlled steps and record the smallest repeatable complex transfer and floor. Invert G at several amplitudes, compare signed fundamentals and resolved harmonic parity, and distinguish distortion from numerical residuals. |
| Gain shunt and charge bookkeeping | Verify the three static T cases and the symbolic C17 branch result, then exercise timed parameter changes with a specified switch model. Track node charge, post-change KCL and continuity of stored state. Physical contact dynamics await hardware evidence. |
| Edges, near-knee drive and deep overload | Refine a continuous-time reference, then run fixed-step trials with identical source definitions. Compare the abrupt probe and the corrected burst. Measure the knee before choosing AS-05 below/above-knee levels. Record extrema, conduction region changes, H2–H10, residual energy, capacitor charge movement and recovery. Extend the recovery window and separate model-change sensitivity from discretization sensitivity. |
| Numerical stress and runtime | Perturb initial estimates, verify Jacobians at cutoff/forward joins and saturation, and record scaled condition estimates, residuals, iteration tails and failure handling. Compare nominal/refined reference settings separately from fixed-step refinements. Test silence, maximum defined input, rate changes and oversampling on the actual callback architecture. |

Use the [AS-10 comparison procedure](10-linear-characterization.md#future-c-dsp-comparison) for matching absolute gain and wrapped phase. AS-05 proposes 50 mV bias-node and 5% resolved bias-current agreement, 0.25 dB and 3° linear transfer limits over 40 Hz–18 kHz, and separate distortion, recovery and aliasing checks. Compare at the declared ports, above a measured numerical reference floor, and report unassessed points explicitly. A proxy model's small numerical error supports L1 parity with that reference. Physical L2/L3 evidence, fitted BC184C parameters and approval of model reductions, production tolerances and CPU/latency budgets remain separate requirements. [AS-05 evidence levels and criteria](05-scope-and-acceptance.md#three-levels-of-evidence)

## Reproduction

Use the AS-09 staged model card and installed ngspice 36. Python 3.10 and its standard library suffice. The probe uses the existing AS-09 audit, deck builder, ngspice invocation and data validation. The script canonicalizes the known tiny-signal initialization failure into an evidence record and still fails for unexpected simulator errors, missing output and malformed data. It writes raw traces and the staged model to new directories outside the checkout. Only a compact [numeric snapshot](../tools/ngspice/ba283-nv/nonlinear-evidence.json) is versioned. [AS-09 model staging](09-ngspice-reference.md#reproduction-and-data)

```bash
model_path=/tmp/2n3904.lib
runs="$(mktemp -d /tmp/amber-signal-as11.XXXXXX)"
tools=tools/ngspice/ba283-nv
python3 -B "$tools/nonlinear_probes.py" --model "$model_path" --out "$runs/first"
python3 -B "$tools/nonlinear_probes.py" --model "$model_path" --out "$runs/repeat"
cmp "$runs/first/nonlinear-probes.json" "$runs/repeat/nonlinear-probes.json"
cmp "$runs/first/nonlinear-probes.json" "$tools/nonlinear-evidence.json"
python3 -B "$tools/run.py" --model "$model_path" --out "$runs/as09"
cmp "$runs/first/as09-burst/transient.dat" \
    "$runs/as09/120ohm-through-d-refined-overload/transient.dat"
```

The intermediate tolerance timeout can be probed separately by inserting `.options reltol=1e-6 vntol=1e-10 abstol=1e-15` immediately before `.control` in a copy of the `open-tiny-refined-+1/run.cir` deck in a new sibling case directory. In that case directory run `LC_ALL=C OMP_NUM_THREADS=1 timeout 90s ngspice -n -b -o ngspice.log run.cir`. Record the elapsed time and last diagnostic. This run can be slow and is deliberately separate from the reproducible suite.

Both the network-isolated GCC 11.4 Debug and Release builds passed CTest 1/1 from empty directories. System-call traces of configure, build and test showed no IPv4 or IPv6 traffic and no ngspice or Python process invocation. [Offline procedure](07-dependencies.md#executed-verification)
