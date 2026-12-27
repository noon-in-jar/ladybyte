# Tables

[Table](api:ui::Table) is a semantic data layout, not a generic horizontal panel.
It uses shared fixed-width column tracks on SDL and Apple native projections
and real HTML table elements on Web. No user-authored JavaScript is required.

| Ladybyte | HTML | Purpose |
| --- | --- | --- |
| Table | table | Tabular data root |
| Caption | caption | Descriptive content before rows |
| Colgroup, Col | colgroup, col | Declare logical column count |
| Thead, Tbody, Tfoot | thead, tbody, tfoot | Header, body and footer groups |
| Tr | tr | Row |
| Th, Td | th, td | Header and data cells |

Use one optional Caption, then optional Colgroup elements, an optional Thead,
either direct Tr rows or Tbody groups, then an optional Tfoot. Each row accepts
Th or Td only. Caption and cells can contain UI widgets (including text,
rich-text blocks, images and interactive controls). Col has no children.
A Colgroup without Col children uses its own span; otherwise its children
declare the count. The table uses the greater of declared and visible row
column counts. Span values are integers from 1 to 1000.

## Imperative

```cpp
auto& table = context.createElement<ui::Table>();
auto& columns = table.createElement<ui::Colgroup>();
columns.createElement<ui::Col>().setColumnSpan(2);
auto& header = table.createElement<ui::Thead>().createElement<ui::Tr>();
auto& word = header.createElement<ui::Th>();
word.setHeaderScope("col");
word.createElement<ui::Label>("Word");
header.createElement<ui::Th>().createElement<ui::Label>("Meaning");
auto& row = table.createElement<ui::Tbody>().createElement<ui::Tr>();
row.createElement<ui::Td>().createElement<ui::Label>("Apfel");
row.createElement<ui::Td>().createElement<ui::Label>("Apple");
```

## LBX

```cpp
return <Table>
  <Style>th, td { padding: 6px; border: 1px solid gray; }</Style>
  <Caption>Vocabulary</Caption>
  <Colgroup><Col span="2"/></Colgroup>
  <Thead><Tr><Th scope="col">Word</Th><Th scope="col">Meaning</Th></Tr></Thead>
  <Tbody><Tr><Td>Apfel</Td><Td>Apple</Td></Tr></Tbody>
  <Tfoot><Tr><Td colspan={2}>One entry</Td></Tr></Tfoot>
</Table>;
```

Column spans occupy contiguous tracks, and inherited RTL mirrors the tracks
without reversing data or keys. Use cell padding, background, border and
typography normally. Keep row/group horizontal padding and margins consistent
to preserve alignment. Native tracks are equal width; per-column CSS width
hints, spanning multiple rows, automatic intrinsic HTML table sizing, collapsed
border conflict resolution and full native assistive table navigation are not
yet implemented. Native headers retain semantic identity and scope; Web projects
the real elements and scope attribute. Browser CSS may additionally style tables
with browser-supported properties, but don't depend on them for native parity.

## Large datasets

`VirtualTableWindow` aliases the existing
[VirtualListWindow](Lists.md) row-viewport and recycling implementation. Configure
fixed or variable heights and a viewport; supply a row-data factory and mount only
the visible indices as keyed Tr descriptions. Keep the Colgroup explicit to
preserve tracks when the visible rows change. The application currently owns
scroll offsets, data loading and any scrollbar controls; static full tables
remain retained. FeatureLab includes a 10,000-item source showing five rows and
recycling their payloads. This does not claim automatic virtualization of
arbitrary retained children.
