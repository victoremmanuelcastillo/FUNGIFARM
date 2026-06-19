#!/bin/bash
# ================================================================
#  FUNGIFARM - USUARIO AUTORIZADO con credenciales correctas
#  Muestra como se ven los datos con TLS + autenticacion valida
# ================================================================

BROKER="10.206.127.36"
PORT=8883
CA="C:/mosquitto/certs/ca.crt"
MOSQ_SUB="C:/Program Files/mosquitto/mosquitto_sub.exe"
MOSQ_PUB="C:/Program Files/mosquitto/mosquitto_pub.exe"

clear
echo ""
echo " ================================================================"
echo "   USUARIO AUTORIZADO con credenciales correctas"
echo "   Monitorea el sistema FUNGIFARM de forma segura"
echo " ================================================================"
echo ""
echo "   Broker  : $BROKER:$PORT"
echo "   Usuario : monitor_readonly"
echo "   TLS     : ca.crt cargado"
echo "   ACL     : permiso de lectura en fungifarm/#"
echo ""

echo " ----------------------------------------------------------------"
echo " Conectando con TLS + autenticacion..."
echo " ----------------------------------------------------------------"
echo " > mosquitto_sub --cafile ca.crt -h $BROKER -p $PORT"
echo "              -u monitor_readonly -P Monitor@... -t fungifarm/#"
echo ""
echo " Esperando mensajes del ESP32 (llegan cada 30 segundos)..."
echo " Ctrl+C para salir"
echo ""
echo " ----------------------------------------------------------------"
echo "  MENSAJES RECIBIDOS (descifrados dentro del canal TLS):"
echo " ----------------------------------------------------------------"
echo ""

"$MOSQ_SUB" --cafile "$CA" \
    -h "$BROKER" -p "$PORT" \
    -u monitor_readonly -P "Monitor@FungiFarm2024!" \
    -t "fungifarm/sensores" \
    -t "fungifarm/sistema" \
    -t "fungifarm/alertas" \
    -v 2>&1
