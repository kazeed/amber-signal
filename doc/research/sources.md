# Historical Neve source catalogue

**Project:** Amber Signal  
**Catalogue created:** 2026-12-20  
**Status:** Source inventory and provenance register; **not** an authorization to redistribute the source files.

This file records third-party engineering documents, historical photographs, and research leads used to understand the Neve 31102 and its antecedents. It is intended to be **tracked in the public Git repository**; the underlying third-party scans and images should be retained locally in `doc/research/private/neve/` pending rights review.

> **Evidence rule:** A historical drawing can document the configuration it depicts, but a drawing of a 1063, 1066, 1080, B112, or BA284 must not automatically be treated as the exact 31102 board revision. Forum quotations, sales advertisements, and unverified transformer ratios are leads—not measured component parameters. Never introduce a value into the DSP model without a circuit-specific citation, an explicit assumption, or documented measurement.

## Source locations and handling

- **Tracked catalogue:** `doc/research/sources.md` (this document).
- **Local-only originals:** `doc/research/private/neve/`, `doc/research/prive/sowter` (ignored by Git)
- **Former tracked locations (already moved by the owner):** `doc/diagrams/0283-allvers.pdf`, `doc/diagrams/0284_preamp_2x_EQ_amp_EX10284+doc.pdf`, and `doc/diagrams/Neve31102scan.pdf`. These paths are retained for provenance and broken-link searches only; they are **not current source locations**. The private destination and Git index state should be verified before committing.
- **Collection date:** 2026-12-20 for the user's new download set, except `Neve1080 Manual.pdf`, whose file timestamp is 2019-03-27. File timestamps establish neither authorship nor original publication dates.
- **Licensing:** Redistribution permission is **not verified** for any of the listed third-party originals. Public availability, inclusion in an institutional archive, and age do not by themselves establish a redistribution license. The MIT license of Amber Signal does not apply to external source documents.
- **Original filenames:** Preserve names exactly for traceability. Do not silently rename files that appear to contain typos (such as `Reess`), and verify duplicates with SHA-256 before deduplication.

## Stable citations for locally archived primary documents

The headings below are permanent citation targets for project documentation. Page numbers
refer to the original PDFs, **not** to the catalogue. The PDFs are stored locally under
`doc/research/private/neve/` and are intentionally not distributed with the project.

<a id="neve-ba283"></a>

### Neve BA283 — EX/10 283

**Local source:** `0283-allvers.pdf` (5 pages). **Drawing:** EX/10 283, BA283 AM/AV;
board schematic p. 2, AV/AVA service p. 3, AM/AMA service p. 4, NV service p. 5.
**Public reference:** [TechnicalAudio BA283 PDF](https://www.technicalaudio.com/neve/neve_pdf/0283-allvers.pdf).
Source identity and redistribution rights remain unverified; page-specific engineering
claims must be checked against the locally archived document.

<a id="neve-ba284"></a>

### Neve BA284 — EX/10,284

**Local source:** `0284_preamp_2x_EQ_amp_EX10284+doc.pdf` (2 pages).
**Drawing:** EX/10,284; layout, parts and gain table p. 1, schematic p. 2.
**Public reference:** [TechnicalAudio BA284 PDF](https://www.technicalaudio.com/neve/neve_pdf/0284_preamp_2x_EQ_amp_EX10284%2Bdoc.pdf).
Source identity and redistribution rights remain unverified.

<a id="neve-31102"></a>

### Neve 31102 — EH10067

**Local source:** `Neve31102scan.pdf` (5 overlapping scans of drawing EH10067).
P. 1 shows TF10015 and initial mic wiring; p. 2 contains output-side wiring;
pp. 3 and 5 show sensitivity-switch sections; p. 4 includes the issue strip.
**Public reference:** [GroupDIY discussion of the 31102 scans](https://groupdiy.com/threads/neve.44877/page-2).
The scans' original uploader, exact public copy, and redistribution rights remain unverified.

### Sowter 9145

**Public Reference**: [Sowter 9145](https://www.sowter.co.uk/specs/9145.php)
**Local sources:**

- 9145-dimensions-drawing.jpg
- 9145-hz-level-ohms-diagram.jpg
- 9145-specs-table.png
- 9145-wiring-diagram.jpg

Keep private. Source belongs to SOWTER.

## 1. Primary circuit and service documents

| Local filename | Origin / source link | What it can support | Verification / open questions |
|---|---|---|---|
| `0283-allvers.pdf` | Existing Amber Signal research file; original distribution URL **not yet recorded** | BA283 / NV board schematic, revisions and component traceability | Establish original provenance, drawing issue, dates, and exact page references. Former `doc/diagrams/` copy has been moved; verify the destination, Git untracking and documentation links. |
| `0284_preamp_2x_EQ_amp_EX10284+doc.pdf` | [Technical Audio BA284 document](https://www.technicalaudio.com/neve/neve_pdf/0284_preamp_2x_EQ_amp_EX10284%2Bdoc.pdf) | BA284 input/EQ amplifier documentation and interconnects | Was present in both the new download directory and the former `doc/diagrams/` location; verify identical bytes before deduplication. Record exact board issue and page references. |
| `Neve31102scan.pdf` | [GroupDIY discussion of Neve 31102 scans](https://groupdiy.com/threads/neve.44877/page-2) | Candidate 31102 channel-level signal path, sensitivity wiring, transformer pins | Establish which post hosts the scan, page numbering, drawing issue, and whether the downloaded five PNG pages correspond to this exact PDF. Former `doc/diagrams/` copy has been moved; verify the destination, Git untracking and documentation links. |
| `Neve1102scan-Page1.png`–`Neve1102scan-Page2.png` | [GroupDIY Neve discussion](https://groupdiy.com/threads/neve.44877/page-2) — **page-level attribution to confirm** | Alternative 1102 revision / input path comparison | Two images in the new download inventory. Do not assume electrical equivalence with 31102. |
| `Neve31102scan-Page1.png`–`Neve31102scan-Page5.png` | [GroupDIY Neve discussion](https://groupdiy.com/threads/neve.44877/page-2) — **page-level attribution to confirm** | High-resolution working views of 31102 drawings | Five image files; inspect for exact page-to-drawing and revision mapping. |
| `Neve1080 Manual.pdf` | **Original URL not recorded** | Cross-reference for Neve channel architecture and board families | Local file dated 2019-03-27; publisher, issue, exact model and rights not yet checked. |
| `master-mbrs-recording_preservation-manuals-Neve (Misc.).pdf` | [Library of Congress, Neve (Misc.)](https://tile.loc.gov/storage-services/master/mbrs/recording_preservation/manuals/Neve%20%28Misc.%29.pdf) | Historical Neve drawings and module-level comparisons | Institutional hosting is provenance, **not** a public-domain finding. Index specific drawing identifiers/pages after inspecting the file. |

## 2. Original-era drawings reproduced in the historical interview

The filenames below appear to come from the Postfade historical series on early Rupert Neve consoles. **The article-level URL is known; original image creator, individual caption, and original scan provenance still require verification.** The date prefix generally describes the historical subject, not the date the image was uploaded or copyrighted.

**Article:** [Early Rupert Neve Consoles and Their Stories — Part Five (1969–1970), Postfade](https://postfade.co.uk/early-rupert-neve-consoles-and-their-stories-part-five-1969-1970-free-grouping-comes-to-the-thames/).

| Local filename | Subject / research purpose | Provenance cautions |
|---|---|---|
| `1968_06-David-Reess-sketchbook-notes-for-B112_B183AV-circuits-from-JT-1200px.jpg` | June 1968 B112/B183AV circuit-development notebook; early silicon amplifier lineage | Filename suggests material supplied via JT; confirm the notebook author, scan custody, drawing label, and date in the image. |
| `1968_10-David-Reess-sketchbook-notes-Channel-input-sensitivity-switch-using-the-3-gang-Elma-switch-1200px.jpg` | October 1968 input sensitivity switch and Elma switch wiring | Name reconstructed from a wrapped PowerShell listing; verify actual filename. Do not transfer gain network to the 31102 without a wiring comparison. |
| `1969-Neve-1063-circuit-_from-JT-1200px.jpg` | 1063 circuit, channel-level BA183/BA283 and BA184/BA284 lineage | The photographed drawing is evidence for its own revision, not TF10015 electrical values. |
| `1969-Neve-1066-module-circuit-1200px.jpg` | 1066 module wiring and amplifier stages | Record drawing number/issue from full-resolution image. |
| `1969-Neve1066-Gain-control-dt.jpg` | 1066 gain-control detail | Useful for comparative control design; verify date and circuit revision. |
| `1969-Neve-1066-more-info-Colour1-1200px.jpg` | Additional 1066-era information | Inspect image before citing specific electrical values. |
| `1969-Thames-Neve-training-Manual-1-via-Mike-Pontin_IMG_1502-BW-1200px.jpg` | Thames/Neve training manual photograph | Filename credits Mike Pontin as intermediary; actual author/rights holder not established. |
| `1970-Thames-A1-Details-1066-1066A-dt.jpg` | Thames A1 / 1066 vs 1066A comparison | Historical context; confirm actual document identifier. |

## 3. Historical device and UI references

These are **visual references**, not primary sources for electrical component values. Photographers and image rights may differ from the original equipment maker; eBay and third-party attribution in filenames should be preserved.

| Local filename | Subject / intended use | Provenance status |
|---|---|---|
| `1969-Neve-1064-900px.jpg` | 1064 exterior, front-panel layout | Photographer/rights unknown. |
| `1969-Neve-1064-Interior-eBay-08-2022-900px.jpg` | 1064 interior construction | Filename indicates 2022 eBay context; seller/photographer unknown. |
| `1969-Neve-1065_via-JT-900px.jpg` | 1065 exterior | `via JT` attribution requires confirmation. |
| `1969-Neve-1066-module-interior-1-1200px.jpg` | 1066 PCB / module construction | Photographer/rights unknown. |
| `1969-Neve-1066-via-Joel-Cameron-900px.jpg` | 1066 exterior | Filename credits Joel Cameron as an intermediary, not necessarily photographer. |
| `1969-Neve-1067-900px-1.jpg` | 1067 exterior | Photographer/rights unknown. |
| `1969-Pair-of-Neve-1063-modules-V2-900px_10.jpg` | Two 1063 modules; mechanical/control comparison | Photographer/rights unknown. |
| `1970-Neve-switching-module-1884-900px_10.jpg` | 1884 switching-module appearance | Not an amplifier-circuit parameter reference. |

For **AS-21 UI**, study control ergonomics, typography, spacing, labeling, knob/toggle arrangements, and materials. Create original UI art rather than copying an unlicensed photograph or a Neve logo.

## 4. Transformer-specific leads (links only; no verified model parameters)

| Reference | What it says or may contain | Evidentiary status |
|---|---|---|
| [GroupDIY — Willesden EM20014 transformer discussion](https://groupdiy.com/threads/willesden-em-20014-transformer-standon-herts-england.67951/) | Post #13 quotes a sales advertisement describing a TF10015/EM20015 with two secondary windings and claimed response; post #21 identifies its WorthPoint source. Later teardown concerns **EM20014**. | Forum quotation / seller claims. **Never transfer EM20014 winding counts to TF10015.** |
| [WorthPoint — Neve input transformer Belclere](https://www.worthpoint.com/worthopedia/neve-input-transformer-belclere-206274201) | Identified as the source of the quoted advertisement; photographs and schematic not independently authenticated here. | Secondary sales listing; unknown test setup and rights. |
| [GroupDIY — OEP transformer measurements](https://groupdiy.com/threads/oep-transformer-measurements.5408/) | A participant reports possession of an EM20015/TF10015 and an intention to compare transformers. | Measurement lead only; no confirmed measured dataset in our catalogue. |
| [Reported TF10015 wiring diagram in sales listing](https://japan-quality-pre-owned.myshopify.com/products/2x-belclere-tf-10015-input-transformer-pair-vintage-neve-console-w-wiring) | Seller claims a pair of TF10015 units and included wiring information. | Unauthenticated seller evidence; corroborate with the exact 31102 drawing. |
| [Neve 33609J service manual](https://media.soniccircus.com/productpdfs/Manuals/Neve/Neve_33609J_manual.pdf) | Cross-product transformer circuit reference. | The 33609's termination is **not** automatically the 31102's termination. |

**Unresolved AS-16 / Issue #37:** authoritative TF10015 turns ratio **for the specified winding connection**, DC winding resistances, magnetizing and leakage inductances, interwinding capacitance, core/saturation characteristics, and exact loading. Do not promote reported 1:2 or 1:4 values into an authoritative specification without reconciling winding configuration and source credibility.

## 5. Historical research and patent cross-checks

- [Postfade interview, Part Five](https://postfade.co.uk/early-rupert-neve-consoles-and-their-stories-part-five-1969-1970-free-grouping-comes-to-the-thames/) — historical descriptions and reproduced engineers' documents. Distinguish interview narration from original source images.
- [GB1082541A](https://patents.google.com/patent/GB1082541A/en) — a patent associated with Arthur Rupert Neve, but about **telephone receivers**, not an identified 31102 or TF10015 microphone preamplifier patent. **Not a design source for AS-16.**
- [USPTO Patent Public Search](https://ppubs.uspto.gov/pubwebapp/) and [Espacenet](https://worldwide.espacenet.com/) — discovery tools, not evidence that a specific preamp patent exists.

## 6. Provenance completion checklist

Before using a historical item to justify a circuit-model change:

1. Record the **exact URL or originating collection**, author/photographer if identifiable, retrieval date, drawing title, number, issue and original date.
2. Record **image/PDF page** and component or pin label; avoid whole-document citations when a precise drawing/page is available.
3. Label the source **primary document**, **reproduction of primary document**, **firsthand measurement**, **secondary account**, or **sales/forum claim**.
4. Distinguish what the source **actually demonstrates** from historical context and inferred equivalence between module revisions.
5. If two documents disagree, retain both claims and identify the revision, wiring, load or measurement conditions that could explain the discrepancy.
6. Track the associated issue/decision (AS-16, AS-17, AS-21, Issue #37) and document a testable consequence before changing DSP constants.
7. Verify rights before publishing the original file. Do not treat GitHub inclusion or an MIT `LICENSE` file as an external work's license.
8. The three `doc/diagrams/` PDF paths have already been moved. Verify no stale links or tracked copies remain; removing them from the current revision does **not** purge earlier commits.

## 7. Inventory and known gaps

The user's 2026-12-20 directory listing contains **26 reference files** (16 JPG, 7 PNG, 3 PDF), excluding the `filelist.txt` inventory itself. The three formerly tracked PDFs, now moved out of `doc/diagrams/`, add **two distinct titles** to that download inventory, because the BA284 PDF filename already appears in the new download list. Thus there are **28 distinct named reference items**, subject to byte-level duplicate checking. The two sets of PNG scan pages may duplicate content within the corresponding PDF; do not infer byte or content identity without inspection.

The current inventory establishes filenames and sizes—not complete original-image attribution or redistribution rights. Exact downloads and all original Git files have **not** been opened and compared for this catalogue. The owner confirms the three former `doc/diagrams/` paths have already been moved. Their exact destination, index state and link updates have not been independently checked here. Update this register when those checks, source pages, document revisions, copyright permissions, SHA-256 hashes, and file-to-page relationships are confirmed.
