Options
===

These are the available options, their default values and a brief description of what they do. The options file is "hot
reloadable" in this app, meaning changes will be reflected upon saving with no restart necessary.

### Dark mode

Set to `true` to enable dark mode. **Default value** is `dark-mode: false`

### Formations

The formations displayed in the "Best XI" window. Rearrange the list or modify it to suit your tactical needs. **Default
value** is:

```
formations:
  - name: "4-4-2"
    positions: GK DL DC DC DR ML MC MC MR ST ST
  - name: "4-3-3"
    positions: GK DL DC DC DR MC MC MC AML AMR ST
  - name: "4-2-3-1"
    positions: GK DL DC DC DR DM DM AML AMC AMR ST
  - name: "4-2-4 IF"
    positions: GK DL DC DC DR DM DM AML AMR ST ST
```
