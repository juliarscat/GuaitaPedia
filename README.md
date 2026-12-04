# GuaitaPedia

**La Viquipèdia catalana de butxaca per al Flipper Zero.**

*El coneixement ha de ser lliure. I no necessita cobertura.*

GuaitaPedia és una aplicació independent per consultar el contingut textual de la Viquipèdia en català sense connexió a Internet. El projecte neix en el marc de [GUAITA Firmware](https://github.com/juliarscat/GUAITA-FIRMWARE), amb la voluntat de facilitar l'accés al coneixement lliure i contribuir a la seva preservació.

Fins i tot en cas d'apocalipsi, és més fàcil dur un Flipper Zero a la butxaca que un ordinador a l'esquena. Això sí: cal bateria!

## Característiques

- 806.802 articles i 454.542 redireccions del bolcat del 1 de desembre de 2026.
- 122.344 categories originals de la Viquipèdia, amb cerca i navegació per subcategories.
- Cerca amb autocompleció: mentre escrius, se suggereix el primer títol coincident.
- Cerca sense accents i lectura amb accents.
- Article a l'atzar des del menú principal.
- Noms llargs de categories en dues línies.
- Lectura paginada amb les fletxes del Flipper Zero.
- Funcionament fora de línia.

La base de dades conté text, encapçalaments i llistes. No inclou imatges ni taules. No és una còpia del lloc web complet ni s'actualitza en temps real.

## Descàrrega i requisits

Versió de l'aplicació: **0.3.1**. Bolcat: **2026-12-01**.

Cal un Flipper Zero amb un firmware compatible amb el FAP i una microSD amb almenys 2,1 GiB lliures. La instal·lació completa ocupa aproximadament 2 GiB. El FAP sol ocupa uns 14 KiB.

Els paquets de distribució es publiquen a l'apartat Releases del repositori quan estan disponibles. El paquet complet inclou el FAP, la base de dades i l'índex de categories. El codi font també es facilita.

##Descàrrega de la base de dades

A causa de la mida de la base de dades de la Viquipèdia catalana i de les limitacions de GitHub, els fitxers següents es distribueixen a través de l'apartat Releases del repositori:

T000.dat

T001.dat

T002.dat

Aquests tres fitxers contenen els articles de la Viquipèdia i són imprescindibles per al funcionament complet de GuaitaPedia.

Un cop descarregats i descomprimits, cal situar-los a la carpeta apps_data/guaitapedia/ de la microSD del Flipper Zero, juntament amb la resta de fitxers de la base de dades.

Clonar o descarregar el repositori no és suficient per disposar de la Viquipèdia completa. Cal descarregar també aquests fitxers des de Releases.

Es recomana disposar d'almenys 2,1 GiB d'espai lliure a la microSD.

## Instal·lació

1. Extreu el paquet descarregat a l'ordinador.
2. Insereix la microSD del Flipper Zero en un lector de targetes.
3. Si ja hi tens la mostra o una instal·lació anterior, guarda una còpia de `apps_data/guaitapedia/` abans de substituir-la.
4. Copia les carpetes `apps` i `apps_data` a l'arrel de la microSD, mantenint-ne l'estructura.
5. Expulsa la targeta de manera segura i torna-la a inserir al Flipper Zero.
6. Obre `apps/Catalanades/guaitapedia.fap` des del navegador d'aplicacions de la microSD. Si el teu GUAITA Firmware ja incorpora l'entrada, també la trobaràs a Catalanades.

Per comprovar la instal·lació, cerca **Barcelona**. Amb la base completa, l'article comença amb «Barcelona (pronunciat en català central)…».

### Actualització des de la versió 0.3

Si ja tens la versió 0.3 amb la base completa i les categories, només cal substituir `apps/Catalanades/guaitapedia.fap` pel de la versió 0.3.1. Si parteixes d'una mostra o d'una altra base de dades, instal·la el paquet complet.

## Codi font i integritat

El codi de l'aplicació es troba a `codi-font/`. Consulta-hi les instruccions de compilació i la llicència de la tipografia DejaVu.

El paquet inclou `SHA256SUMS.txt` per comprovar la integritat dels fitxers que hi consten.

La compatibilitat amb altres versions o variants del firmware no es pressuposa: el FAP ha de ser compatible amb l'API del firmware instal·lat.

## Captures de pantalla

<table>
  <tr>
    <td align="center">
      <img src="captures/1.png" width="384"><br>
      Menú d'aplicacions
    </td>
    <td align="center">
      <img src="captures/2.png" width="384"><br>
      Integració a Catalanades
    </td>
  </tr>
  <tr>
    <td align="center">
      <img src="captures/3.png" width="384"><br>
      Menú principal de GuaitaPedia
    </td>
    <td align="center">
      <img src="captures/4.png" width="384"><br>
      Lectura d'un article
    </td>
  </tr>
  <tr>
    <td align="center">
      <img src="captures/5.png" width="384"><br>
      Navegació per categories
    </td>
    <td align="center">
      <img src="captures/6.png" width="384"><br>
      Cerca de categories
    </td>
  </tr>
</table>

## Llicències i atribucions

- Codi de GuaitaPedia: [GNU GPL-3.0](LICENSE).
- Contingut enciclopèdic: [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/), amb les excepcions i atribucions específiques aplicables. Vegeu [LICENSE-DATA.txt](LICENSE-DATA.txt).
- Tipografia DejaVu: llicència pròpia, inclosa a `codi-font/Llicencia-DejaVu.txt`.
- Autoria dels articles i procedència: [ATTRIBUTIONS.md](ATTRIBUTIONS.md) i `apps_data/guaitapedia/atribucions.tsv.gz` al paquet complet.

GuaitaPedia és un projecte independent, no afiliat ni avalat per la Wikimedia Foundation. Els articles s'han adaptat al dispositiu; la informació pot ser incompleta, contenir errors o haver quedat desactualitzada.

## Incidències i suggeriments

Si detectes un problema, indica la versió de GuaitaPedia, la versió del firmware, l'article o categoria afectats i els passos per reproduir-lo. Això facilita la revisió i la correcció.

Consulta el [registre de canvis](CHANGELOG.md).

Gràcies a tota la comunitat viquipedista per fer possible el coneixement lliure.

Nota: La documentació tècnica ha estat elaborada i revisada amb l'assistència de Gepi (intel·ligència artificial).
