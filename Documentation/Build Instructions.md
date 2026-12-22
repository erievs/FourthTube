 curl -s -L -X POST "https://m.youtube.com/youtubei/v1/browse?key=AIzaSyAO_FJ2SlqU8Q4STEHLGCilw_Y9_11qcW8&prettyPrint=false"   -H "Content-Type: application/json"   -H "User-Agent: Mozilla/5.0 (X11; Linux x86_64; rv:133.0) Gecko/20100101 Firefox/133.0"   -H "X-YouTube-Client-Name: 1"   -H "X-YouTube-Client-Version: 2.20261201.01.00"   -d '{
    "context": {
      "client": {
        "hl": "en",
        "gl": "US",
        "clientName": "MWEB",
        "clientVersion": "2.20261201.01.00"
      }
    },
    "browseId": "UCOpNcN46UbXVtpKMrmU4Abg"
  }' | python3 -m json.tool > response.json


