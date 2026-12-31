# Menu: INVENTORY

Every row of this group as the menu shows it. **Maturity**: see [[Feature maturity|Feature-maturity]]. **Spec**: the feature's specification with acceptance criteria, where written.

## Weapons

**Give**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Weapon set › Weapon set | choice | Released | normal | – |
| Weapon set › GIVE | action | Stable | normal | [`weapons.give-set`](Feature-specifications#weaponsgive-set) |
| Give weapons › EVERY WEAPON | row | Stable | normal | [`weapons.give-every`](Feature-specifications#weaponsgive-every) |
| › Select a weapon to inspect or equip if already owned | action | Released | normal | – |

**Ammo**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Never reload | toggle | Stable | normal | – |
| Infinite reserve ammo | toggle | Stable | normal | – |
| Exploding shots | toggle | Stable | normal | – |
| Explosive ammo cheat | toggle | Stable | normal | – |
| Fire ammo cheat | toggle | Stable | normal | – |
| Impact effect | choice | Stable | normal | – |

**Fire modes**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Fire modes | toggle | Testing | normal | – |
| Next fire mode | action | Testing | normal | – |
| Fire modes in missions too | toggle | Testing | normal | – |

**Damage**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| One shot is enough | toggle | Stable | normal | – |
| Weapon damage | choice | Lab | normal | – |
| NPC melee damage | choice | Stable | normal | – |

## Workshop

**Weapon in hand**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Weapon studio | action | Released | normal | – |

## Items & money

**Cash**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Cash › Cash amount | choice | Released | normal | – |
| Cash › ADD | action | Stable | risky | [`money.wallet`](Feature-specifications#moneywallet) |

**Bank**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Bank › Bank amount | choice | Released | normal | – |
| Bank › DEPOSIT | action | Stable | risky | [`money.deposit`](Feature-specifications#moneydeposit) |

**Items**

| Row | Kind | Maturity | Risk | Spec |
|---|---|---|---|---|
| Item category | choice | Released | normal | – |
| Item amount | row | Released | normal | – |
| Food and drinks: top up | row | Released | normal | [`money.wallet-items`](Feature-specifications#moneywallet-items) |
| Panel: Cash, bank, stash | action | Released | normal | – |
| Panel: Wallet | action | Released | normal | – |

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
