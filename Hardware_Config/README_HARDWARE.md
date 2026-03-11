# Configuração de Hardware do CYD-YellowCheap-Esp32-PC-Monitor (TFT_eSPI)

Esses arquivos são necessários para configurar a biblioteca **TFT_eSPI** no Arduino IDE para que o display da **LilyGo T-Display-S3** funcione corretamente.

## Como Restaurar o Hardware:

1. Localize a pasta das suas bibliotecas Arduino (geralmente em `Documentos/Arduino/libraries`).
2. Entre na pasta `TFT_eSPI`.
3. Substitua (ou edite) os seguintes arquivos pelos que estão nesta pasta `Hardware_Config`:
   - `User_Setup_Select.h` -> Coloque na raiz de `TFT_eSPI/`.
   - `Setup206_LilyGo_T_Display_S3.h` -> Coloque dentro de `TFT_eSPI/User_Setups/`.

---

## Arquivos Guardados Aqui:

- **`User_Setup.h`**: Configuração padrão (backup).
- **`User_Setup_Select.h`**: Define qual setup usar (está configurado para usar o Setup 206).
- **`Setup206_LilyGo_T_Display_S3.h`**: A configuração real dos pinos da T-Display-S3.
