# Vehicle alerts

Alert numbers of command `36`, described in [Vehicle data](vehicle-data.md#alerts). The list comes from the table at `003f58e0` of `Manager.exe` 2.99.0, with 225 entries `[code]`. None was observed on the tested unit. The descriptions are summaries, not the exact texts shown on the screen.

Numbers are hexadecimal. The table also groups them by icon.

## Diagnosis and engine

| Number | Alert |
|---|---|
| `0` | Diagnosis completed without faults |
| `F0`, `F1` | Diagnosis in progress, completed |
| `1`, `21` | Engine temperature too high; same, stop the vehicle |
| `3`, `22` | Coolant level too low, refill |
| `4`, `23` | Check the engine oil level, refill |
| `5`, `24` | Engine oil pressure too low; same, stop the vehicle |
| `205`, `206` | Oil change due, oil pressure low |
| `F`, `25` | Risk of clogging of the particle filter |
| `81` | Particle filter additive too low |
| `204` | Diesel filter overloaded |
| `27` | Fuel circuit disabled |
| `E1` | Fuel circuit disabled, second entry |
| `29`, `7D` | Water in the diesel filter |
| `7E`, `203` | Engine management fault, engine malfunction |
| `7F`, `31` | Emissions system fault; same, starting prevented |
| `8A` | Battery charge or electrical supply fault |
| `1000` | Engine fault, stop the vehicle |
| `4008` | Electrical circuit fault |
| `4009` | Battery low, start the engine |
| `E0` | Fuel level too low |

## Starting and ignition

| Number | Alert |
|---|---|
| `20` | Remove the key |
| `28`, `E3`, `211` | Battery of the remote control |
| `2A`, `7B` | To start, brake and select `N`; `N` or `P` |
| `20F`, `210` | To start, press the clutch, the brake |
| `21D`, `21E` | To start, select `N`; `N` or `P` |
| `83`, `220`, `8000` | Electronic immobilizer fault |
| `215` | Close the boot or use the spare key |
| `219`, `21A` | Key outside the vehicle, key not detected |
| `21B` | Turn the ignition off with the button |
| `301` | The engine must be running |
| `303` | Air conditioning requires the engine to be running |
| `1008` | Restart manually |
| `198` | Start-stop system fault |

## Transmission

| Number | Alert |
|---|---|
| `6E`, `7A` | Gearbox fault |
| `D7` | Move the automatic gearbox to `P` |
| `201`, `202` | Transmission overheated, transmission malfunction |
| `21F` | Vehicle not in park, select `P` |
| `4001`, `4002` | Select `N`; select `N` and turn the ignition off |
| `4004` | Press the clutch fully |

## Brakes

| Number | Alert |
|---|---|
| `8`, `208` | Brake system fault |
| `2E`, `67` | Brake pads worn |
| `209` | Brake fluid too low |
| `6A`, `20A` | ABS fault |
| `D9` | Handbrake |
| `26`, `4005` | Release, apply the parking brake |
| `2D` | Parking brake fault |
| `2F`, `30` | Parking brake released, applied |
| `4003` | Parking brake fully applied |
| `4000`, `4006` | Press the park button and the brake; press the brake |
| `21C` | Door open, apply the brake |

## Steering, suspension and stability

| Number | Alert |
|---|---|
| `11`, `12`, `6C` | Suspension fault. `11` limits the speed to 90 km/h |
| `13`, `6D`, `20C` | Power steering fault |
| `216`–`218` | Steering locked, malfunction, malfunction requiring service |
| `4007` | Steering lock fault |
| `6B` | Stability or traction control fault |
| `20B`, `222` | Stability control off, on |
| `2000` | Fault of the system that prevents rolling back |
| `2001`–`2004` | Traction mode: normal, mud, snow, sand |

## Lights and wipers

| Number | Alert |
|---|---|
| `34` | Turn the lights off |
| `73` | Ambient light sensor fault |
| `74`, `A0`, `300A` | Side light bulb |
| `75`, `76` | Automatic headlamp adjustment fault, directional headlamp fault |
| `9A`, `300E` | Dipped beam bulb |
| `9B`, `300D` | Main beam bulb |
| `9C` | Brake light bulb |
| `9D`, `300F` | Fog light bulb |
| `9E`, `3013` | Direction indicator fault |
| `9F`, `3012` | Reversing light bulb |
| `20D`, `20E` | Left, right direction indicator bulb |
| `3000`–`3002` | Check the brake lights: rear right, rear left, third light |
| `3003`–`3009` | Check the dipped beam, main beam, front fog, rear fog, direction indicators, reversing and side lights |
| `300B`, `300C` | Rear right, rear left brake light bulb |
| `3010`, `3011` | Left, right reversing light bulb |
| `12F`, `130` | Automatic wipers on, off |
| `131`, `132` | Automatic headlamps on, off |
| `214` | Automatic wipers or lights fault |
| `DF` | Washer fluid too low |

## Doors, seat belts and safety

| Number | Alert |
|---|---|
| `133`, `134` | Automatic door locking on, off |
| `137`, `138` | Child lock on, off |
| `19B`, `19C` | Doors locked, unlocked |
| `302` | Driver door open |
| `2B` | Active bonnet fault |
| `78`, `207` | Airbag or seat belt pretensioner fault, airbag fault |
| `19D`, `19E` | Passenger airbag on, off |
| `D2` | Front seat belts not fastened |
| `D3` | Rear seat belts fastened |
| `F7`–`F9` | Rear seat belt unfastened: left, center, right |
| `5000`–`5002` | Seat belt not fastened: driver, front passenger, front passengers |
| `5003`, `5004` | Rear left seat belt unfastened, fastened |
| `5005`, `5006` | Rear center seat belt unfastened, fastened |
| `5007`, `5008` | Rear right seat belt unfastened, fastened |
| `5009`–`500B` | Rear seat belts fastened: none, one, right and center |
| `212`, `213` | Alarm fault, interior monitoring off |
| `221` | Alarm triggered |

## Driving assistance and parking

| Number | Alert |
|---|---|
| `6F` | Speed control fault |
| `CD`, `CE` | Cruise control not possible: speed too low, no speed set |
| `88`, `89` | Parking assistance fault, space measurement fault |
| `199`, `19A` | Parking assistance on, off |
| `13D` | Parking not recommended |
| `97` | Lane departure warning fault |
| `2005` | Collision detection fault |
| `9000`–`9002` | Parking space: suitable, difficult, unsuitable |
| `9003`, `9004` | Distance to the vehicle ahead not available: poor visibility, starting |
| `9005` | Measuring, up to 20 km/h |
| `9006` | Choose the side with the direction indicator |
| `A000`–`A002` | 40, 10 and 0 km/h |

## Tires

| Number | Alert |
|---|---|
| `E5`, `E8` | Tire pressure not monitored, too low |
| `6000`–`6003` | Puncture: rear left, rear right, front left, front right |
| `6004`–`6007` | Adjust the pressure, same order |

## Hybrid and economy

| Number | Alert |
|---|---|
| `32` | Economy mode off, unsuitable temperature |
| `1001`, `1002` | Economy mode on, off |
| `1003` | Hybrid system active |
| `1004`–`1006` | Hybrid system fault: stop the vehicle, repair needed, speed restricted |
| `1007` | Electric mode not available |

## Convertible roof

| Number | Alert |
|---|---|
| `7000`–`7003` | Movement not possible: outside temperature too low, speed too high, boot open, screen not deployed |
| `7004`, `7005` | Movement completed, complete the movement immediately |
| `7006` | Mechanism fault |
| `7007`–`700B` | Movement not possible: rear window open, cassette not locked, system too hot, engine off, handbrake released |

## Other

| Number | Alert |
|---|---|
| `2C` | Adjustable wing fault, speed restricted |
| `33` | Reset not possible while driving |
| `35` | Entry without text |
| `D8` | Risk of ice |
| `2006` | Trailer connection fault |
| `10000000`, `10000001` | Select the auxiliary or the A/V input of the vehicle. Generated by `Manager.exe` |
| `10000002` | Slide to unlock. Generated by `Manager.exe` |

## Door messages

The door command `29` uses the same window, with numbers generated by `Manager.exe` `[code 001264f4]`: `71` to `75` when a door opens and `77` to `7B` when it closes, for front left, front right, rear left, rear right and boot.
