# AS-01 — Source gaps and discrepancies

The [source inventory](01-source-inventory.md) records the local page evidence. Component values below document unresolved source differences. They are unsuitable as fitted-part selections without a matching assembly revision or hardware evidence.

## Discrepancies

| Question | Evidence | Resolution needed |
| --- | --- | --- |
| Which BA283 output components apply? | `0283-allvers.pdf` p. 2, `EX/10 283`, shows TR3 as 2N3055 and C4/C6/C7 as 80 µF/25 V. P. 3 AV parts list gives T3 as BDY61. P. 4 AM/AMA lists TR3 as 2N3055 and C4/C6/C7 as 100 µF/25 V. | Establish revision and variant applicability from dated assembly lists, change notices or physical parts. |
| Which BA283 input capacitors apply? | `0283-allvers.pdf` p. 2, `EX/10 283`, shows C12 22 µF/25 V, C13 125 µF/4 V and C17 400 µF/4 V. P. 3 AV lists 80 µF/64 V, 125 µF/4 V and 400 µF/4 V respectively. P. 5 NV lists 22 µF/25 V, 100 µF/4 V and 330 µF/4 V. | Tie component values to the fitted board revision and resolve whether the differences reflect variant, revision or documentation errors. |
| Which BA284 capacitors apply? | `0284_preamp_2x_EQ_amp_EX10284+doc.pdf` p. 2, `EX/10,284`, shows C6 as 125 µF/4 V and C15/C23 as 64 µF/4 V. P. 1 parts list shows 100 µF/4 V for these entries. | Obtain a revision-matched list or change record and check fitted boards. |
| How should the input gain tables be read? | The BA283NV notes say 5 dB steps, but the table jumps from 33 to 43 dB (`0283-allvers.pdf`, p. 5, `EX10283`). The BA284 table includes 38 dB and gives different resistor entries for some shared gain values (`0284_preamp_2x_EQ_amp_EX10284+doc.pdf`, p. 1). | Recover complete service notes and gain/feedback conditions for each board. Module switch settings must be traced from `EH10067` and `EK20149`. |
| Does EH10067 establish every 31102 variant? | `Neve31102scan.pdf` p. 1 shows TF10015 and p. 4 shows an issue 5 entry. An earlier input-transformer variant is reported in the [GroupDIY discussion](https://groupdiy.com/threads/neve-31102-information.15627/), with no corresponding earlier drawing in the checkout. | Confirm module designation from an uncropped title block or factory drawing index. Confirm any variant history through dated drawings, change notices or serial-linked hardware. |

## Missing references for modelling

| Required evidence | Why it matters |
| --- | --- |
| Complete high-resolution EH10067, with drawing index, title block, revision history and full perimeter | Confirm the module designation and reference revision, resolve connections across tile boundaries, and recover the cropped top-edge block, output termination and change notes. |
| 31102 assembly drawing, BOM and connector or console harness drawings tied to the same revision | Establish installed board populations, the relationship between the mic pre-EQ output and the line input, connector pinout, grounding, rails and any console-dependent loading. |
| Complete sensitivity switch `EK20149` and applicable EQ/filter switch documentation, including cited `EK20107` and `EK20065` | Establish contact mappings, wafer positions, all gain states and unambiguous off settings. |
| Revision-matched BA283/AV and BA284 assembly lists and full service notes, plus the schematics and parts lists for BA194/A, BA182/A, BA205 and BA211/A | Resolve component differences and permit stage-level circuit transcription. The module drawing gives external wiring for the filter and EQ networks. |
| Specifications or measurements for TF10015, LO1166 and any independently verified alternatives, under documented loading and bias | Identify winding ratios and resistances, reactive parameters, operating levels and nonlinear behaviour. Names and symbols provide insufficient data for a transformer model. |
| Factory performance or service test procedures and measurements from a serial-identified 31102 | Establish acceptance targets for gain, frequency response, clipping and distortion, with switch settings, measurement levels and terminations recorded. |
| Provenance and redistribution permission for each historical reference | Confirm who digitised or supplied each file, who can grant permission, and what the grant covers. The surviving board drawing notices and the archive cover leave permission unresolved. |

## Next research task

Acquire an uncropped EH10067 and its drawing index or revision-matched parts schedule. Confirm the module designation and option set, then trace the mic input through the sensitivity switch and amplifier-board pins to terminal D. Record each unresolved connection or fitted component before selecting a first circuit stage for simulation.
