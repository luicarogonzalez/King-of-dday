# Where the scripts of this folder deploy to. Copy it as target.ps1 (git ignores that one) and put yours.
$PROJECT = "my-gcp-project"
$ZONE    = "southamerica-west1-b"
$VM      = "user@my-machine"
$ACCOUNT = "000000000000-compute@developer.gserviceaccount.com"   # the one that the API runs with
$HOSTIP  = "0.0.0.0"
