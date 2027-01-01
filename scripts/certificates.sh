#!/bin/sh
# certificates.sh [folder] [names...] creates a CA and the servers' certificate.
# With an existing CA, renews an expired certificate or adds the missing names.
set -eu
# Stops Git for Windows' sh from converting /CN=... to a path.
export MSYS_NO_PATHCONV=1

if [ $# -gt 0 ]; then
  dir=$1
  shift
else
  cd "$(dirname "$0")/.."
  dir=tls
fi
# Probably a host name without the folder first, which mkdir would create.
case $dir in
  */*) ;;
  *.*)
    if [ ! -d "$dir" ]; then
      echo "certificates: the folder comes first, then the names:" \
        "scripts/certificates.sh tls $dir" >&2
      exit 1
    fi
    ;;
esac
mkdir -p "$dir"
cd "$dir"

sha256() {
  openssl x509 -noout -fingerprint -sha256 | sed 's/.*=//'
}

# SHA-256 fingerprint of the CA, which ends server.crt, in four lines like in the client.
fingerprint() {
  [ "$(grep -c 'BEGIN CERTIFICATE' server.crt)" -ge 2 ] || return 0
  sent=$(awk '/BEGIN CERTIFICATE/ { last = "" } { last = last $0 "\n" }
    END { printf "%s", last }' server.crt | sha256)
  if [ -f ca.crt ] && [ "$(sha256 < ca.crt)" != "$sent" ]; then
    echo "certificates: ca.crt isn't the authority at the end of server.crt," \
      "which is the one players see" >&2
  fi
  echo "certificates: players compare the authority's SHA-256 fingerprint" \
    "with the one their client shows, before they trust it."
  echo "$sent" | awk -F: '{ for (i = 1; i <= NF; i += 8) {
      line = $i
      for (j = i + 1; j < i + 8 && j <= NF; j++) line = line ":" $j
      print "  " line
    } }'
}

names="DNS:localhost, IP:127.0.0.1, DNS:login, DNS:server"
for name in "$@"; do
  # IP addresses need a separate type of subject alternative name.
  case $name in
    *:*) names="$names, IP:$name" ;;
    *[!0-9.]*) names="$names, DNS:$name" ;;
    *) names="$names, IP:$name" ;;
  esac
done

if [ -f server.crt ]; then
  have=$(openssl x509 -in server.crt -noout -text |
    sed -n '/Subject Alternative Name/{n;s/^ *//;s/IP Address:/IP:/g;p;}')
  lacking=$(echo "$names" | tr ',' '\n' | sed 's/^ *//' | while read -r name; do
    case ", $have, " in
      (*", $name, "*) ;;
      (*) echo "$name" ;;
    esac
  done)
  expired=
  openssl x509 -in server.crt -noout -checkend 0 > /dev/null || expired=yes
  if [ -z "$lacking" ] && [ -z "$expired" ]; then
    echo "certificates: $dir has them already, for $have"
    # server.crt lacked the CA before 0.116.0.
    if [ "$(grep -c 'BEGIN CERTIFICATE' server.crt)" = 1 ] && [ -f ca.crt ]; then
      if ! openssl verify -CAfile ca.crt server.crt > /dev/null; then
        echo "certificates: ca.crt didn't sign server.crt, which stays as" \
          "it is" >&2
        exit 1
      fi
      cat ca.crt >> server.crt
      echo "certificates: server.crt has its authority after it now," \
        "which the servers send once they start again"
    fi
    fingerprint
    exit 0
  fi
  if [ ! -f ca.key ]; then
    echo "certificates: $dir has no ca.key to sign a new certificate with" >&2
    exit 1
  fi
  # Unquoted, so that printf gets one argument per name.
  [ -n "$lacking" ] && names="$have$(printf ', %s' $lacking)" || names=$have
fi

cat > openssl.cnf <<END
[req]
distinguished_name = name
[name]
[authority]
basicConstraints = critical, CA:true
keyUsage = critical, keyCertSign
[servers]
basicConstraints = critical, CA:false
keyUsage = critical, digitalSignature
extendedKeyUsage = serverAuth
subjectAltName = $names
END

if [ ! -f ca.key ]; then
  # Private key of the CA.
  (umask 077 && openssl ecparam -name prime256v1 -genkey -noout -out ca.key)
  openssl req -new -x509 -key ca.key -days 3650 -subj "/CN=nanoMMO authority" \
    -config openssl.cnf -extensions authority -out ca.crt
  made="a certificate authority and the servers' certificate"
else
  made="the servers' certificate, from the authority it had,"
  again="; start the servers again to use it"
fi

openssl ecparam -name prime256v1 -genkey -noout -out server.key
# Readable for the containers' user.
chmod 644 server.key
openssl req -new -key server.key -subj "/CN=nanoMMO servers" \
  -config openssl.cnf -out server.csr
openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key \
  -set_serial "0x$(openssl rand -hex 16)" -days 825 \
  -extfile openssl.cnf -extensions servers -out server.crt
# The chain includes the CA, so a client can show its fingerprint on first use.
cat ca.crt >> server.crt

rm openssl.cnf server.csr
echo "certificates: made $made in $dir, for $names${again:-}"
fingerprint
