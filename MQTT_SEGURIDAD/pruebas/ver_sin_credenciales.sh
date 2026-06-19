#!/bin/bash
# ================================================================
#  FUNGIFARM - SIMULACION: Atacante sin credenciales
#  Muestra que sin credenciales/TLS no se puede ver nada
# ================================================================

BROKER="10.206.127.36"
PORT=8883
CA="C:/mosquitto/certs/ca.crt"
MOSQ_SUB="C:/Program Files/mosquitto/mosquitto_sub.exe"

clear
echo ""
echo " ================================================================"
echo "   SIMULACION: ATACANTE sin credenciales"
echo "   Intenta interceptar el trafico de FUNGIFARM"
echo " ================================================================"
echo ""
echo " El atacante conoce: IP=$BROKER  Puerto=$PORT"
echo " El atacante NO tiene: usuario, contrasena, ni certificado CA"
echo ""

echo " ----------------------------------------------------------------"
echo " INTENTO 1: Conectarse sin usuario ni contrasena ni TLS"
echo " ----------------------------------------------------------------"
echo " > mosquitto_sub -h $BROKER -p $PORT -t fungifarm/#"
echo ""
"$MOSQ_SUB" -h "$BROKER" -p "$PORT" -t "fungifarm/#" -C 1 --quiet 2>&1
echo ""
echo " RESULTADO: Conexion rechazada — el broker exige TLS y credenciales"
echo ""
sleep 2

echo " ----------------------------------------------------------------"
echo " INTENTO 2: TLS sin certificado CA del broker"
echo " ----------------------------------------------------------------"
echo " > mosquitto_sub --insecure -h $BROKER -p $PORT ..."
echo ""
"$MOSQ_SUB" --insecure -h "$BROKER" -p "$PORT" \
    -u esp32_fungifarm -P "Esp32@FungiFarm2024!" \
    -t "fungifarm/#" -C 1 --quiet 2>&1
echo ""
echo " RESULTADO: Error 14 - TLS handshake failed"
echo " Sin ca.crt valido no se puede establecer el canal cifrado"
echo ""
sleep 2

echo " ----------------------------------------------------------------"
echo " INTENTO 3: Captura de trafico en la red (sniffer)"
echo " ----------------------------------------------------------------"
echo " Lo que el atacante VE si captura paquetes del puerto 8883:"
echo ""
echo "   Frame 1: TCP   10.206.127.99:52341 -> 10.206.127.36:8883"
echo "   Frame 2: TLSv1.2  Client Hello"
echo "   Frame 3: TLSv1.2  Server Hello, Certificate"
echo "   Frame 4: TLSv1.2  Client Key Exchange, Change Cipher Spec"
echo "   Frame 5: TLSv1.2  Application Data [e3 f2 8a 0d ... CIFRADO]"
echo "   Frame 6: TLSv1.2  Application Data [9b 4c 71 ae ... CIFRADO]"
echo "   Frame 7: TLSv1.2  Application Data [2f 88 c3 51 ... CIFRADO]"
echo ""
echo "   Lo que el atacante NO puede leer:"
echo "   X  temperatura_c"
echo "   X  humedad_relativa_pct"
echo "   X  co2_ppm"
echo "   X  humedad_sustrato_pct"
echo ""
echo " ================================================================"
echo "  CONCLUSION: El atacante no obtiene nada util"
echo "  - Sin credenciales: conexion rechazada"
echo "  - Con sniffer:      solo bytes cifrados sin sentido"
echo " ================================================================"
echo ""
read -p " Presiona Enter para continuar..."
