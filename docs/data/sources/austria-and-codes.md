# Austria as a second country, and the official codes

Research only. Nothing here is approved: the choice is yours. No data was
copied into the repository; every download went to a temporary folder outside
it (/private/tmp/claude-501/-Users-paoloproni--cache-claude-hfi--Users-paoloproni-progetti-positions-elm/1d9c1c71-6901-4ff9-94c2-2d44421404dc/scratchpad/sources).
All downloads were made on 2026-11-19. Every number below was computed from
the downloaded files, not from memory.

Licence rule applied here: public domain, CC0, CC BY and equivalents that ask
only for attribution. Excluded on sight: ODbL and CC BY-SA (copyleft), CC
BY-NC (no commercial use), CC BY-ND (no changes), and anything without a clear
licence.

---

## A. Austrian administrative hierarchy (states, districts, municipalities)

The two best sources are below. Both describe the same three levels and agree
on the counts.

### A1. STATISTIK AUSTRIA, regional lists (Gemeindeliste + Politische Bezirke)

- Address:
  - https://www.statistik.at/verzeichnis/reglisten/gemliste_knz.csv (municipalities)
  - https://www.statistik.at/verzeichnis/reglisten/polbezirke.csv (districts and states)
  - Landing page: https://www.statistik.at/services/tools/regionale-internationale-daten/regionale-daten-und-gliederungen/regionale-gliederungen
- Licence: **not a named open licence.** These two files sit on www.statistik.at,
  which is covered by the site terms, not by the open-data licence. The terms
  (https://www.statistik.at/ueber-uns/aufgaben-und-grundsaetze/rechtsgrundlagen/impressum)
  say, in the original: the product and its data are protected by copyright,
  all rights reserved to Statistik Austria; naming the source "STATISTIK
  AUSTRIA" it is permitted to reproduce, distribute and make the contents
  publicly available for commercial and non-commercial purposes; when data are
  used in part or otherwise changed, a note must say that the contents were
  edited. In substance this is attribution-only, with no copyleft, no
  non-commercial clause and no ban on changes, so it fits your rule, but it is
  a bespoke permission text rather than CC BY. The same terms page points to a
  separate licence for the open-data portal (see the caveat in section F).
- Format and size: CSV, semicolon-separated, UTF-8.
  gemliste_knz.csv 78 622 bytes, 2118 lines; polbezirke.csv 4 321 bytes, 121 lines.
- Date of the data: both files carry "Gebietsstand 2026" and the creation
  stamp "Erstellt am: 12.11.2026"; HTTP Last-Modified of gemliste_knz.csv is
  Thu, 12 Nov 2026 07:18:33 GMT.
- Downloaded and read, first lines of gemliste_knz.csv:

```
Gemeindeliste sortiert nach Gemeindekennziffer, Gebietsstand 2026;;;;;
Erstellt am:;12.11.2026 08:13:39;;;;
Gemeindekennziffer;Gemeindename;Gemeindecode;Status;PLZ des Gem.Amtes;weitere Postleitzahlen
10101;Eisenstadt;10101;SR;7000;
10301;Breitenbrunn am Neusiedler See;10301;M;7091;
```

  and of polbezirke.csv:

```
Politische Bezirke, Gebietsstand 2026;;;;
Bundeslandkennziffer;Bundesland;Kennziffer pol. Bezirk;Politischer Bezirk;Politischer Bez. Code
1;Burgenland;101;Eisenstadt(Stadt);101
1;Burgenland;102;Rust(Stadt);102
```

- Levels, official names and node counts (counted in the files):
  - Level 1: **Bundesland** (federal state): **9**
    (Burgenland, Kärnten, Niederösterreich, Oberösterreich, Salzburg,
    Steiermark, Tirol, Vorarlberg, Wien)
  - Level 2: **Politischer Bezirk** (political district): **94**
  - Level 3: **Gemeinde** (municipality): **2092** distinct Gemeindekennziffer
    in 2114 data rows. The extra rows are Vienna: Wien is one municipality
    (Gemeindekennziffer 90001) but is listed with its 23 Gemeindebezirke, each
    with its own Gemeindecode (92201, 92301, ...). Vienna is at the same time a
    state, a district and a municipality, so any import needs a rule for it.
- Stable code per node: **yes.** The Gemeindekennziffer is a 5-digit code whose
  first digit is the state and whose first three digits are the district
  (10101 = state 1, district 101, municipality 01), so the whole hierarchy is
  derivable from the code. Codes change only on mergers; Statistik Austria
  publishes the annual Gebietsstand, and the file name is stable.

### A2. GeoNames country dump for Austria

- Address: https://download.geonames.org/export/dump/AT.zip
  (licence page: https://www.geonames.org/about.html)
- Licence: **Creative Commons Attribution 4.0** (CC BY 4.0), stated in the
  readme.txt inside the archive I downloaded: "This work is licensed under a
  Creative Commons Attribution 4.0 License, see
  https://creativecommons.org/licenses/by/4.0/". Attribution only, no
  copyleft. Licence text: https://creativecommons.org/licenses/by/4.0/legalcode
- Format and size: ZIP with tab-separated text, 1 571 270 bytes compressed;
  AT.txt inside is 6 119 733 bytes.
- Date of the data: HTTP Last-Modified Thu, 19 Nov 2026 02:45:31 GMT (the dump
  is rebuilt daily).
- Downloaded and read; the administrative levels are the feature codes ADM1,
  ADM2, ADM3, whose counts are **ADM1 9, ADM2 94, ADM3 2114** - the same
  picture as A1 (2114 including Vienna's districts).
- Stable code per node: **partly.** Every row has a GeoNames ID, stable within
  GeoNames, and the admin1/admin2/admin3 columns carry the Austrian official
  codes (state number, Bezirk Kennziffer, Gemeindekennziffer), so it can be
  joined to A1.

### Difference between A1 and A2

- A1 is the official national source; A2 is a third party that republishes the
  official codes together with its own IDs and coordinates.
- A1 has a clear, dated Gebietsstand (2026) and is tiny and easy to parse; A2
  is a daily snapshot without a stated legal reference date.
- A1's licence is a bespoke attribution text; A2's is plain CC BY 4.0.
- A2 adds coordinates, population and alternate names; A1 has none of these but
  adds the postal code of each municipal office.
- A1 gives the district of a municipality only through the Kennziffer digits;
  A2 gives explicit admin1/admin2/admin3 columns and names.

---

## B. Austrian postal codes with the places each code covers

### B1. RTR (telecom and postal regulator), Postleitzahlen-Verzeichnis

- Address: https://data.rtr.at/api/v1/tables/plz.csv
  (dataset portal https://data.rtr.at/ , explanation page
  https://www.rtr.at/TKP/aktuelles/veroeffentlichungen/veroeffentlichungen/Postleitzahlen.de.html)
- Licence: **free works / no copyright restriction.** The terms page
  https://www.rtr.at/rtr/service/opendata/OD_Nutzungsbedingungen.de.html says
  that official announcements and works produced for official use are "Freie
  Werke" under § 7 of the Austrian Copyright Act and enjoy no copyright
  protection, so there is no legal restriction on use; attribution ("RTR-GmbH
  - data.rtr.at") is asked for as netiquette, not as a licence condition. That
  is public-domain-like with an attribution request: inside your rule. Legal
  basis of the publication: § 36 Postmarktgesetz. Note it is not a named CC
  licence, and the netiquette adds a non-legal request not to use the data for
  criminal, racist or similar content.
- Format and size: CSV, UTF-8, 209 212 bytes, 2732 lines (also offered as
  xlsx, xml, json; updated monthly).
- Date of the data: no Last-Modified header on the API; the page states monthly
  updates, and every row carries its own validity dates (gueltigab,
  gueltigbis). All 2731 rows I downloaded are currently valid (empty
  gueltigbis).
- Downloaded and read, first lines:

```
plz,ort,bezirk,bundesland,gueltigab,gueltigbis,plztyp,internextern,adressierbar,postfach
1010,Wien,"Wien  1.,Innere Stadt",W,1972-01-01,,PLZ-Adressierung,extern,Ja,Ja
1020,Wien,"Wien  2.,Leopoldstadt",W,1972-01-01,,PLZ-Adressierung,extern,Ja,Ja
```

- Content: 2234 distinct codes in 2731 rows. Each row is a code with its
  delivery locality (ort), its district (bezirk) and its state. It does **not**
  carry the Gemeindekennziffer, so joining to the hierarchy means matching by
  name or going through B2.

### B2. GeoNames postal codes for Austria

- Address: https://download.geonames.org/export/zip/AT.zip
  (readme: https://download.geonames.org/export/zip/readme.txt)
- Licence: **CC BY 4.0**, stated in the readme.txt inside the archive I
  downloaded. Licence text: https://creativecommons.org/licenses/by/4.0/legalcode
  The readme also says countries are added only when the national postal
  service publishes under a compatible licence.
- Format and size: ZIP with tab-separated text, 264 129 bytes compressed;
  AT.txt inside is 2 077 668 bytes, 19 225 rows.
- Date of the data: HTTP Last-Modified Thu, 19 Nov 2026 02:57:57 GMT.
- Downloaded and read, first lines (country, code, place, state, state code,
  district, district code, municipality, Gemeindekennziffer, lat, lon,
  accuracy):

```
AT	7000	Kleinhöflein im Burgenland	Burgenland	01	Eisenstadt Stadt	101	Eisenstadt	10101	47.8415	16.5041	4
AT	7000	Sankt Georgen am Leithagebirge	Burgenland	01	Eisenstadt Stadt	101	Eisenstadt	10101	47.85	16.55	4
AT	7000	Eisenstadt	Burgenland	01	Eisenstadt Stadt	101	Eisenstadt	10101	47.8457	16.5233	4
```

### The two cardinality questions (computed on B2, which carries the municipality code)

- **Can one postal code cover more than one municipality? Yes.** 2377 distinct
  codes map to 2120 distinct Gemeindekennziffern; **1066 codes (45 %) cover
  more than one municipality**, and the worst code covers **9** municipalities.
  B1 shows the same effect from the other side: 450 of its codes appear with
  several rows, for example 2852 Hochneukirchen is listed under the districts
  Wiener Neustadt(Land), Neunkirchen, Oberwart and Hartberg-Fürstenfeld, so a
  single code can even cross state borders.
- **Can one municipality have more than one code? Yes.** **1108 of 2120
  municipalities (52 %) have more than one code**, and the maximum is **27**
  codes for one municipality. A1 confirms this independently: 970 of its 2114
  rows fill the column "weitere Postleitzahlen" besides the office code.
- Consequence for Positions: the current model, one code resolving to exactly
  one place, does not hold for Austria. The MessagePack format already has the
  format-2 variant in which a code maps to a list of places (see
  experiments/ram-vs-mmap/tools/build_msgpack.c), which matches these numbers.

### Difference between B1 and B2

- B1 is the official regulator's list, legally required and monthly; B2 is a
  third-party aggregation refreshed daily.
- B1 names the delivery locality, district and state but gives no municipality
  code; B2 gives place, state, district **and** Gemeindekennziffer, so it joins
  directly to the hierarchy, and adds coordinates.
- B1 has validity dates per row (history of codes); B2 has no dates at all.
- B1 is 2234 codes against B2's 2377; the difference is that B2 lists more
  place rows per code and includes codes B1 marks differently. Counts were
  taken from the two files as downloaded, no attempt was made to reconcile them.
- Licence shape differs: statutory "free work" (B1) against CC BY 4.0 (B2).

### Postal source rejected

- **Österreichische Post, Postlexikon / PLZ Verzeichnis**
  (https://www.post.at/g/c/postlexikon): the download exists, but the page
  carries the company's own terms of use and no open licence statement. Under
  your rule, no clear licence means do not use it. I did not download it.

---

## C. ISO 3166-2 codes for Austria and Italy

- Source: **Wikidata**, property P300 (ISO 3166-2 code), queried live.
  - Address (SPARQL endpoint): https://query.wikidata.org/sparql
  - Query used: all items with P300 starting "AT-" or "IT-", with labels.
- Licence: **CC0 1.0** (public domain dedication) for all Wikidata statements:
  https://www.wikidata.org/wiki/Wikidata:Licensing , text at
  https://creativecommons.org/publicdomain/zero/1.0/legalcode
- Format and size: CSV answer, 3 781 bytes, 141 lines.
- Date of the data: the query ran on 2026-11-19; Wikidata is continuously
  edited, so the answer is a live snapshot, not a dated edition.
- Downloaded and read:

```
code,itemLabel
AT-1,Burgenland
AT-2,Carinthia
AT-3,Lower Austria
...
IT-45,Emilia-Romagna
IT-RA,Province of Ravenna
```

- Counts: **Austria 9 codes** (AT-1 .. AT-9, exactly the nine Bundesländer);
  **Italy 131 codes**, of which 20 numeric (the regions, e.g. IT-45
  Emilia-Romagna) and 111 letter codes (the province level, e.g. IT-RA
  Ravenna). The 111 is larger than today's 107 provinces because ISO 3166-2:IT
  still carries codes for province-level units that Italy has reorganised;
  check the subset you need before using it.
- Note on the official source: ISO itself publishes the lists on the Online
  Browsing Platform (https://www.iso.org/obp/ui/#search), but that content is
  under ISO copyright with no open licence, so by your rule it cannot be used
  as a data source. Wikidata is the open carrier of the same codes. I found no
  second open source for ISO 3166-2 that I could verify: the copies on
  Wikipedia are CC BY-SA (copyleft, excluded), and the datahub.io copies give
  no clear licence statement.

---

## D. Official national codes of the places in the Italian sample data

The sample tree is italy / emilia-romagna / ravenna / russi / 48026.

- Source: **ISTAT**, "Codici statistici delle unità amministrative
  territoriali: comuni, città metropolitane, province e regioni", permanent
  link to the list of Italian municipalities.
  - Address: https://www.istat.it/storage/codici-unita-amministrative/Elenco-comuni-italiani.csv
  - Catalogue page found through search: https://www4.istat.it/it/archivio/6789
- Licence: **CC BY 4.0.** The ISTAT legal page
  https://www.istat.it/note-legali/ states that, unless indicated otherwise,
  all contents of the site are under Creative Commons Attribution 4.0
  ("Licenza CC-by Creative Commons 4.0"), with attribution and no additional
  restrictions. Licence text: https://creativecommons.org/licenses/by/4.0/legalcode
- Format and size: CSV, semicolon-separated, Latin-1 encoded, 1 126 843 bytes,
  7896 municipality rows.
- Date of the data: HTTP Last-Modified Fri, 26 Jan 2024 10:33:36 GMT, and the
  file contains 7896 municipalities. I could not open the ISTAT page that
  names the edition (the URL I tried returned 404), so I report the file date
  as served and do not claim an edition label.
- Downloaded and read; the row for Russi, with the column names of the file:

| Field (ISTAT column) | Value |
|---|---|
| Codice Regione | 08 |
| Denominazione Regione | Emilia-Romagna |
| Codice dell'Unità territoriale sovracomunale | 039 |
| Codice Provincia (Storico) | 039 |
| Denominazione dell'Unità territoriale sovracomunale | Ravenna |
| Sigla automobilistica | RA |
| Progressivo del Comune | 016 |
| Codice Comune formato alfanumerico | 039016 |
| Codice Comune formato numerico | 39016 |
| Denominazione in italiano | Russi |
| Codice Catastale del comune (Belfiore) | H642 |
| Codice NUTS1 2024 | ITH |
| Codice NUTS2 2024 | ITH5 |
| Codice NUTS3 2024 | ITH57 |
| Flag comune capoluogo | 0 |

- So, for the three nodes of the sample data:
  - **italy** -> ISO 3166-1 alpha-2 **IT** (the country code already used).
  - **emilia-romagna** -> ISTAT region code **08**, ISO 3166-2 **IT-45**.
  - **ravenna** -> ISTAT province code **039**, car plate **RA**, ISO 3166-2
    **IT-RA**, NUTS3 **ITH57**.
  - **russi** -> ISTAT municipality code **039016**, cadastral (Belfiore) code
    **H642**.
  - **48026** stays the postal code (CAP); it is not in this ISTAT file.
- Cross-checks computed on the same file: Emilia-Romagna has 330
  municipalities, of which 18 in the province of Ravenna.
- Note: the ISTAT file has no ISO 3166-2 column; the ISO codes above come from
  section C. The CAP is in neither; the Italian CAP-to-municipality list is a
  separate question that this turn did not cover (see "left out").

---

## E. Licence summary

| Source | Used for | Licence | Fits your rule |
|---|---|---|---|
| Statistik Austria reglisten (A1) | AT hierarchy | statistik.at site terms: attribution, commercial use allowed, changes must be marked | yes in substance, but not a named open licence |
| GeoNames dump (A2) | AT hierarchy | CC BY 4.0 | yes |
| RTR plz (B1) | AT postal codes | § 7 UrhG free work, attribution asked as netiquette | yes |
| GeoNames postal (B2) | AT postal codes | CC BY 4.0 | yes |
| Wikidata P300 (C) | ISO 3166-2 AT and IT | CC0 1.0 | yes |
| ISTAT municipality list (D) | IT national codes | CC BY 4.0 | yes |
| Österreichische Post Postlexikon | AT postal codes | no clear licence | no, rejected |
| ISO Online Browsing Platform | ISO 3166-2 | ISO copyright, no open licence | no, rejected |
| Wikipedia ISO 3166-2 lists | ISO 3166-2 | CC BY-SA (copyleft) | no, rejected |
| OpenStreetMap | both | ODbL (copyleft) | no, not examined further |

## F. What stopped me, and what I left out

- **data.statistik.gv.at could not be downloaded.** Every attempt to reach the
  open-data portal (terms page and the dataset page OGDEXT_GEM_1) failed: first
  an HTTP/2 stream error, then a connection reset, and finally the server
  answered with "Aufgrund der zahlreichen Anfragen kann diese Seite zur Zeit
  nicht bereitgestellt werden" (too many requests). So I could **not** verify
  by download the CC BY 4.0 licence of the Statistik Austria open-data portal.
  Search results say that portal is CC BY 4.0 with the attribution "Datenquelle:
  STATISTIK AUSTRIA - data.statistik.gv.at", but I am not reporting that as
  verified. If you prefer a named CC licence for the official hierarchy rather
  than the site terms of A1, this portal is the thing to re-check when it
  answers again; the same data are mirrored to data.gv.at.
- The data.gv.at catalogue API returned 404 on the path I tried, so dataset
  identifiers and licence fields there are unverified too.
- Left out on purpose, as outside this turn: the Italian CAP list (which CAP
  covers which comune) and any check of whether an Italian CAP can span
  comuni; Austrian Ortschaften (the level below Gemeinde, which is what the
  postal files actually name); Vienna's 23 Gemeindebezirke as a possible fourth
  level; geometries and coordinates; population; any plan for how to model
  countries, levels or multi-place codes in the service; and any download of
  the rejected sources.
- I did not reconcile the differing code counts between B1 (2234) and B2
  (2377), and I did not check how either treats post-box-only codes beyond
  noting that all RTR rows I downloaded are of type "PLZ-Adressierung".
- Nothing is marked as approved, and no file outside this report was created.
