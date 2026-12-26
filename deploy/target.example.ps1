# Where the scripts of this folder deploy to. Copy it as target.ps1 (git ignores that one) and put yours.
$PROJECT = "my-gcp-project"
$ZONE    = "southamerica-west1-b"
$VM      = "user@my-machine"
$ACCOUNT = "000000000000-compute@developer.gserviceaccount.com"   # the one that the API runs with
$HOSTIP  = "0.0.0.0"
$REGION   = "southamerica-west1"
$REGISTRY = "vrx-api"                                          # the repository of images in Artifact Registry
$APIHOST  = "kon-api-000000000000.southamerica-west1.run.app"   # where Cloud Run puts it: name-projectnumber.region.run.app
